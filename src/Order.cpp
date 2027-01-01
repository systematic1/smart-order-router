#include "Order.hpp"
#include <sstream>
#include <iomanip>
#include <cmath>

namespace sor {

Order::Order(OrderId id, Symbol symbol, const Side side, const OrderType type,
             const Quantity quantity, const Price limitPrice, const TimeInForce tif)
    : id_(std::move(id))
    , symbol_(std::move(symbol))
    , side_(side)
    , type_(type)
    , quantity_(quantity)
    , limitPrice_(limitPrice)
    , tif_(tif)
    , isParent_(false)
    , createdAt_(std::chrono::system_clock::now())
{
}

Order::Order(OrderId id, Symbol symbol, const Side side, const OrderType type,
             const Quantity quantity, const Price limitPrice, const TimeInForce tif,
             const bool isParent)
    : Order(std::move(id), std::move(symbol), side, type, quantity, limitPrice, tif)
{
    isParent_ = isParent;
}

void Order::applyFill(const Quantity qty, const Price px) {
    if (qty <= 0 || filledQty_ + qty > quantity_)
        return;

    const double notional = avgFillPrice_ * static_cast<double>(filledQty_) +
                      px * static_cast<double>(qty);
    filledQty_ += qty;
    avgFillPrice_ = notional / static_cast<double>(filledQty_);

    if (filledQty_ >= quantity_)
        status_ = OrderStatus::Filled;
    else
        status_ = OrderStatus::PartiallyFilled;
}

void Order::addChild(std::shared_ptr<Order> child) {
    if (child) {
        child->setParentId(id_);
        children_.push_back(std::move(child));
    }
}

std::string Order::toString() const {
    std::ostringstream oss;
    oss << "Order[" << id_
        << " parent=" << (parentId_.empty() ? "-" : parentId_)
        << " " << symbol_
        << " " << sideToString(side_)
        << " " << orderTypeToString(type_)
        << " qty=" << quantity_
        << " filled=" << filledQty_
        << " leaves=" << leavesQty()
        << " limit=" << std::fixed << std::setprecision(4) << limitPrice_
        << " avgPx=" << avgFillPrice_
        << " status=" << statusToString(status_)
        << (rejectReason_.empty() ? "" : " reason=" + rejectReason_)
        << "]";
    return oss.str();
}

} // namespace sor
