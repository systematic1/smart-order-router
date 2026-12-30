#include "SmartOrderRouter.hpp"
#include <iostream>
#include <algorithm>
#include <sstream>

namespace sor {

SmartOrderRouter::SmartOrderRouter(MarketDataSimulator& mds, FIXEngine& fixEngine)
    : mds_(mds)
    , fix_(fixEngine)
{
    validator_ = std::make_shared<PreTradeValidator>();
    regChecker_ = std::make_shared<RegulationChecker>();
    twapGen_ = std::make_shared<TWAPGenerator>();
}

void SmartOrderRouter::setConfig(const RouterConfig& cfg) {
    config_ = cfg;
}

void SmartOrderRouter::setValidator(std::shared_ptr<PreTradeValidator> v) {
    validator_ = std::move(v);
}

void SmartOrderRouter::setRegChecker(std::shared_ptr<RegulationChecker> r) {
    regChecker_ = std::move(r);
}

void SmartOrderRouter::setTWAPGenerator(std::shared_ptr<TWAPGenerator> t) {
    twapGen_ = std::move(t);
}

void SmartOrderRouter::onExecution(ExecCallback cb) {
    execCb_ = std::move(cb);
}

OrderId SmartOrderRouter::generateOrderId() {
    std::ostringstream oss;
    oss << "ORD" << orderSeq_++;
    return oss.str();
}

SmartOrderRouter::SubmitResult SmartOrderRouter::submitOrder(
    const Symbol& symbol, Side side, OrderType type,
    Quantity quantity, Price limitPrice, TimeInForce tif, bool useTWAP)
{
    SubmitResult result;
    OrderId id = generateOrderId();
    result.orderId = id;

    auto order = std::make_shared<Order>(id, symbol, side, type, quantity,
                                         limitPrice, tif, /*isParent=*/true);

    // 1. Pre-trade validation
    auto val = validator_->validate(*order);
    if (!val.passed) {
        order->setRejectReason(val.reason);
        result.accepted = false;
        result.message = "Pre-trade validation failed: " + val.reason;
        result.order = order;
        std::lock_guard<std::mutex> lock(mutex_);
        orders_[id] = order;
        return result;
    }

    // 2. Regulation checks
    auto quotes = mds_.getAllQuotes(symbol);
    auto reg = regChecker_->check(*order, quotes);
    if (!reg.passed) {
        order->setRejectReason(reg.ruleName + ": " + reg.reason);
        result.accepted = false;
        result.message = "Regulation check failed [" + reg.ruleName + "]: " + reg.reason;
        result.order = order;
        std::lock_guard<std::mutex> lock(mutex_);
        orders_[id] = order;
        return result;
    }

    // 3. Accepted – optionally create TWAP children or single child
    order->setStatus(OrderStatus::Pending);
    result.accepted = true;
    result.message = "Order accepted";
    result.order = order;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        orders_[id] = order;
    }

    bool doTWAP = useTWAP || config_.useTWAP;
    if (doTWAP && twapGen_) {
        twapGen_->setNumSlices(config_.twapSlices);
        twapGen_->setDurationSeconds(config_.twapDurationSec);
        auto children = twapGen_->createChildOrders(*order, "TWAP");

        for (auto& child : children) {
            order->addChild(child);
            std::lock_guard<std::mutex> lock(mutex_);
            orders_[child->id()] = child;
        }

        result.message += " (TWAP schedule with " +
                          std::to_string(children.size()) + " slices)";
    }
    else {
        // Immediate chunking into child orders of defaultChunkSize
        Quantity remaining = quantity;
        int chunkIdx = 0;

        while (remaining > 0) {
            Quantity chunk = std::min(remaining, config_.defaultChunkSize);
            if (chunk < config_.minChunkSize && remaining > config_.minChunkSize) {
                chunk = config_.minChunkSize;
            }

            OrderId cid = "CHLD-" + id + "-" + std::to_string(chunkIdx++);
            auto child = std::make_shared<Order>(
                cid, symbol, side, type, chunk, limitPrice, tif);

            child->setParentId(id);
            order->addChild(child);

            {
                std::lock_guard<std::mutex> lock(mutex_);
                orders_[cid] = child;
            }
            remaining -= chunk;
        }

        result.message += " (chunked into " +
                          std::to_string(order->children().size()) + " children)";
    }

    return result;
}

std::vector<RoutingDecision> SmartOrderRouter::decideRouting(const Order& order) const {
    std::vector<RoutingDecision> decisions;
    const auto quotes = mds_.getAllQuotes(order.symbol());
    if (quotes.empty())
        return decisions;

    // Sort venues by best price for the side
    std::vector<Quote> sorted = quotes;
    if (order.side() == Side::Buy) {
        std::sort(sorted.begin(), sorted.end(),
                  [](const Quote& a, const Quote& b) {
                      return a.askPrice < b.askPrice;
                  });
    }
    else {
        std::sort(sorted.begin(), sorted.end(),
                  [](const Quote& a, const Quote& b) {
                      return a.bidPrice > b.bidPrice;
                  });
    }

    Quantity remaining = order.leavesQty();
    for (const auto& q : sorted) {
        if (remaining <= 0)
            break;

        Quantity avail = (order.side() == Side::Buy) ? q.askSize : q.bidSize;
        Price px = (order.side() == Side::Buy) ? q.askPrice : q.bidPrice;

        if (avail <= 0 || px <= 0.0)
            continue;

        // Limit check
        if (order.type() == OrderType::Limit && order.limitPrice() > 0.0) {
            if (order.side() == Side::Buy && px > order.limitPrice())
                continue;
            if (order.side() == Side::Sell && px < order.limitPrice())
                continue;
        }

        Quantity take = std::min(remaining, avail);
        RoutingDecision d;
        d.venueId = q.venueId;
        d.quantity = take;
        d.expectedPrice = px;
        d.reason = "Best price on " + q.venueId;
        decisions.push_back(d);
        remaining -= take;

        if (!config_.aggressiveRouting)
            break; // only top of book
    }

    return decisions;
}

void SmartOrderRouter::routeChild(const OrderPtr& child, const RoutingDecision& decision) const {
    // Create a temporary order sized to the decision for FIX send
    const auto sendOrder = std::make_shared<Order>(
        child->id(), child->symbol(), child->side(), child->type(),
        decision.quantity, child->limitPrice(), child->tif());
    sendOrder->setParentId(child->parentId());

    fix_.sendNewOrder(*sendOrder, decision.venueId);
}

void SmartOrderRouter::handleFill(const ExecutionReport& er) {
    std::lock_guard<std::mutex> lock(mutex_);
    reports_.push_back(er);

    const auto it = orders_.find(er.orderId);
    if (it == orders_.end())
        return;

    const OrderPtr order = it->second;
    if (er.status == OrderStatus::Rejected || er.status == OrderStatus::Cancelled) {
        if (er.lastQty == 0) {
            order->setStatus(er.status);
            if (!er.text.empty())
                order->setRejectReason(er.text);
        }
    }

    if (er.lastQty > 0) {
        order->applyFill(er.lastQty, er.lastPx);
    }

    // Update parent if this is a child
    if (order->isChild()) {
        auto pit = orders_.find(order->parentId());
        if (pit != orders_.end()) {
            updateParentFromChildren(pit->second);
        }
    }

    if (execCb_) {
        // release lock before callback? keep simple for demo
        execCb_(er);
    }
}

void SmartOrderRouter::updateParentFromChildren(const OrderPtr& parent) {
    Quantity totalFilled = 0;
    double notional = 0.0;
    bool anyActive = false;
    bool allDone = true;

    for (const auto& child : parent->children()) {
        totalFilled += child->filledQty();
        notional += child->avgFillPrice() * static_cast<double>(child->filledQty());

        if (child->status() == OrderStatus::Pending ||
            child->status() == OrderStatus::New ||
            child->status() == OrderStatus::PartiallyFilled)
        {
            anyActive = true;
            allDone = false;
        }
        if (child->status() != OrderStatus::Filled &&
            child->status() != OrderStatus::Rejected &&
            child->status() != OrderStatus::Cancelled)
        {
            allDone = false;
        }
    }

    // Re-apply total to parent
    if (totalFilled > parent->filledQty()) {
        const Quantity delta = totalFilled - parent->filledQty();
        const Price avg = (totalFilled > 0) ? (notional / static_cast<double>(totalFilled)) : 0.0;
        // Simple overwrite of fill state
        parent->applyFill(delta, avg); // approximate
    }

    if (parent->leavesQty() <= 0) {
        parent->setStatus(OrderStatus::Filled);
    }
    else if (anyActive) {
        parent->setStatus(OrderStatus::PartiallyFilled);
    }
    else if (allDone && parent->filledQty() > 0) {
        parent->setStatus(OrderStatus::PartiallyFilled); // residual cancelled
    }
}

void SmartOrderRouter::process() {
    // Wire FIX executions
    fix_.onExecutionReport([this](const ExecutionReport& er) {
        handleFill(er);
    });

    std::vector<OrderPtr> pendingChildren;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [id, order] : orders_) {
            if (order->isChild() &&
                (order->status() == OrderStatus::New ||
                order->status() == OrderStatus::Pending) &&
                order->leavesQty() > 0)
            {
                pendingChildren.push_back(order);
            }
        }
    }

    for (auto& child : pendingChildren) {
        auto decisions = decideRouting(*child);
        if (decisions.empty()) {
            // No liquidity – leave pending or cancel depending on TIF
            continue;
        }

        // For simplicity route the whole child to the best venue
        // (could split further across venues)
        const RoutingDecision& best = decisions.front();

        // Adjust quantity if decision is smaller
        if (best.quantity < child->quantity()) {
            // still send what we can
        }

        child->setStatus(OrderStatus::Pending);
        routeChild(child, best);
    }
}

OrderPtr SmartOrderRouter::getOrder(const OrderId& id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = orders_.find(id);
    return (it != orders_.end()) ? it->second : nullptr;
}

std::vector<OrderPtr> SmartOrderRouter::getActiveOrders() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<OrderPtr> active;

    for (const auto& [id, o] : orders_) {
        if (o->status() == OrderStatus::New ||
            o->status() == OrderStatus::Pending ||
            o->status() == OrderStatus::PartiallyFilled)
        {
            active.push_back(o);
        }
    }

    return active;
}

std::vector<ExecutionReport> SmartOrderRouter::getExecutionReports() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return reports_;
}

} // namespace sor
