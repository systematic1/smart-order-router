#include "FIXEngine.hpp"
#include <iostream>
#include <random>

namespace sor {

FIXEngine::FIXEngine(const std::string& senderCompId)
    : senderCompId_(senderCompId)
{
}

void FIXEngine::registerVenue(const VenueId& venueId, VenuePtr venue) {
    std::lock_guard<std::mutex> lock(mutex_);
    venues_[venueId] = std::move(venue);
    seqNums_[venueId] = 1;
}

FIXMessage FIXEngine::sendNewOrder(const Order& order, const VenueId& venueId) {
    std::lock_guard<std::mutex> lock(mutex_);

    int seq = seqNums_[venueId]++;
    auto msg = makeNewOrderSingle(
        order.id(), order.symbol(), order.side(), order.type(),
        order.quantity(), order.limitPrice(), order.tif(),
        senderCompId_, venueId, seq);

    const std::string encoded = msg.encode();
    sentLog_.push_back(encoded);

    // Immediately simulate venue matching in-process
    simulateVenueMatch(order, venueId, msg);

    return msg;
}

void FIXEngine::onExecutionReport(ExecHandler handler) {
    execHandler_ = std::move(handler);
}

void FIXEngine::processIncoming(const FIXMessage& msg) {
    std::lock_guard<std::mutex> lock(mutex_);
    recvLog_.push_back(msg.encode());
}

void FIXEngine::simulateVenueMatch(const Order& order, const VenueId& venueId,
                                   const FIXMessage& /*nos*/) {
    auto it = venues_.find(venueId);
    if (it == venues_.end() || !it->second) {
        // Reject
        ExecutionReport er;
        er.orderId = order.id();
        er.parentOrderId = order.parentId();
        er.venueId = venueId;
        er.symbol = order.symbol();
        er.side = order.side();
        er.status = OrderStatus::Rejected;
        er.text = "Unknown venue";
        er.timestamp = std::chrono::system_clock::now();

        if (execHandler_)
            execHandler_(er);
        return;
    }

    VenuePtr venue = it->second;
    if (!venue->isAvailable()) {
        ExecutionReport er;
        er.orderId = order.id();
        er.parentOrderId = order.parentId();
        er.venueId = venueId;
        er.symbol = order.symbol();
        er.side = order.side();
        er.status = OrderStatus::Rejected;
        er.text = "Venue not available";
        er.timestamp = std::chrono::system_clock::now();

        if (execHandler_)
            execHandler_(er);
        return;
    }

    // Get quote for the symbol
    Quote q = venue->getQuote(order.symbol());
    Quantity filled = 0;
    Price fillPx = 0.0;

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> dist(0.0, 1.0);

    if (dist(gen) > venue->fillProbability()) {
        // Partial or no fill – for simplicity treat as reject/cancel for IOC style
        ExecutionReport er;
        er.orderId = order.id();
        er.parentOrderId = order.parentId();
        er.venueId = venueId;
        er.symbol = order.symbol();
        er.side = order.side();
        er.status = OrderStatus::Cancelled;
        er.text = "No liquidity / random miss";
        er.leavesQty = order.quantity();
        er.timestamp = std::chrono::system_clock::now();

        if (execHandler_)
            execHandler_(er);
        return;
    }

    if (order.side() == Side::Buy) {
        if (q.askSize <= 0 || q.askPrice <= 0.0) {
            ExecutionReport er;
            er.orderId = order.id();
            er.parentOrderId = order.parentId();
            er.venueId = venueId;
            er.symbol = order.symbol();
            er.side = order.side();
            er.status = OrderStatus::Cancelled;
            er.text = "No ask liquidity";
            er.leavesQty = order.quantity();
            er.timestamp = std::chrono::system_clock::now();

            if (execHandler_)
                execHandler_(er);
            return;
        }

        if (order.type() == OrderType::Limit && order.limitPrice() > 0.0 &&
                    q.askPrice > order.limitPrice()) {
            ExecutionReport er;
            er.orderId = order.id();
            er.parentOrderId = order.parentId();
            er.venueId = venueId;
            er.symbol = order.symbol();
            er.side = order.side();
            er.status = OrderStatus::Cancelled;
            er.text = "Limit price not marketable";
            er.leavesQty = order.quantity();
            er.timestamp = std::chrono::system_clock::now();

            if (execHandler_)
                execHandler_(er);
            return;
        }

        filled = std::min(order.quantity(), q.askSize);
        fillPx = q.askPrice;
    }
    else {
        if (q.bidSize <= 0 || q.bidPrice <= 0.0) {
            ExecutionReport er;
            er.orderId = order.id();
            er.parentOrderId = order.parentId();
            er.venueId = venueId;
            er.symbol = order.symbol();
            er.side = order.side();
            er.status = OrderStatus::Cancelled;
            er.text = "No bid liquidity";
            er.leavesQty = order.quantity();
            er.timestamp = std::chrono::system_clock::now();

            if (execHandler_)
                execHandler_(er);
            return;
        }
        if (order.type() == OrderType::Limit && order.limitPrice() > 0.0 &&
                q.bidPrice < order.limitPrice())
        {
            ExecutionReport er;
            er.orderId = order.id();
            er.parentOrderId = order.parentId();
            er.venueId = venueId;
            er.symbol = order.symbol();
            er.side = order.side();
            er.status = OrderStatus::Cancelled;
            er.text = "Limit price not marketable";
            er.leavesQty = order.quantity();
            er.timestamp = std::chrono::system_clock::now();

            if (execHandler_)
                execHandler_(er);
            return;
        }

        filled = std::min(order.quantity(), q.bidSize);
        fillPx = q.bidPrice;
    }

    ExecutionReport er;
    er.orderId = order.id();
    er.parentOrderId = order.parentId();
    er.venueId = venueId;
    er.symbol = order.symbol();
    er.side = order.side();
    er.lastQty = filled;
    er.lastPx = fillPx;
    er.cumQty = filled;
    er.leavesQty = order.quantity() - filled;
    er.status = (er.leavesQty == 0) ? OrderStatus::Filled : OrderStatus::PartiallyFilled;
    er.timestamp = std::chrono::system_clock::now();

    // Build and log the FIX ExecutionReport
    int seq = seqNums_[venueId]++;
    auto erMsg = makeExecutionReport(er, venueId, senderCompId_, seq);
    recvLog_.push_back(erMsg.encode());

    if (execHandler_)
        execHandler_(er);
}

} // namespace sor
