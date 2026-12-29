#pragma once

#include "Types.hpp"
#include <string>
#include <vector>
#include <memory>

namespace sor {

class Order {
public:
    Order(OrderId id, Symbol symbol, Side side, OrderType type,
          Quantity quantity, Price limitPrice = 0.0,
          TimeInForce tif = TimeInForce::Day);

    // Parent order constructor that may spawn children
    Order(OrderId id, Symbol symbol, Side side, OrderType type,
          Quantity quantity, Price limitPrice, TimeInForce tif,
          bool isParent);

    const OrderId& id() const { return id_; }
    const OrderId& parentId() const { return parentId_; }
    const Symbol& symbol() const { return symbol_; }
    Side side() const { return side_; }
    OrderType type() const { return type_; }
    Quantity quantity() const { return quantity_; }
    Quantity filledQty() const { return filledQty_; }
    Quantity leavesQty() const { return quantity_ - filledQty_; }
    Price limitPrice() const { return limitPrice_; }
    Price avgFillPrice() const { return avgFillPrice_; }
    OrderStatus status() const { return status_; }
    TimeInForce tif() const { return tif_; }
    bool isParent() const { return isParent_; }
    bool isChild() const { return !parentId_.empty(); }
    const Timestamp& createdAt() const { return createdAt_; }
    const std::string& rejectReason() const { return rejectReason_; }

    void setParentId(const OrderId& pid) { parentId_ = pid; }
    void setStatus(OrderStatus s) { status_ = s; }
    void setRejectReason(const std::string& reason) {
        rejectReason_ = reason;
        status_ = OrderStatus::Rejected;
    }

    // Apply a fill
    void applyFill(Quantity qty, Price px);

    // Child management (for parent orders)
    void addChild(std::shared_ptr<Order> child);
    const std::vector<std::shared_ptr<Order>>& children() const { return children_; }

    std::string toString() const;

private:
    OrderId id_;
    OrderId parentId_;
    Symbol symbol_;
    Side side_;
    OrderType type_;
    Quantity quantity_;
    Quantity filledQty_{0};
    Price limitPrice_{0.0};
    Price avgFillPrice_{0.0};
    OrderStatus status_{OrderStatus::New};
    TimeInForce tif_;
    bool isParent_{false};
    Timestamp createdAt_;
    std::string rejectReason_;
    std::vector<std::shared_ptr<Order>> children_;
};

using OrderPtr = std::shared_ptr<Order>;

} // namespace sor
