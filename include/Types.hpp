#pragma once

#include <string>
#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>
#include <map>

namespace sor {

using Timestamp = std::chrono::system_clock::time_point;
using OrderId = std::string;
using VenueId = std::string;
using Symbol = std::string;
using Quantity = int64_t;
using Price = double;

enum class Side {
    Buy,
    Sell
};

enum class OrderType {
    Market,
    Limit
};

enum class OrderStatus {
    New,
    Pending,
    PartiallyFilled,
    Filled,
    Rejected,
    Cancelled
};

enum class TimeInForce {
    Day,
    IOC,   // Immediate or Cancel
    FOK,   // Fill or Kill
    GTC
};

inline std::string sideToString(Side s) {
    return s == Side::Buy ? "BUY" : "SELL";
}

inline std::string statusToString(OrderStatus s) {
    switch (s) {
        case OrderStatus::New: return "NEW";
        case OrderStatus::Pending: return "PENDING";
        case OrderStatus::PartiallyFilled: return "PARTIAL";
        case OrderStatus::Filled: return "FILLED";
        case OrderStatus::Rejected: return "REJECTED";
        case OrderStatus::Cancelled: return "CANCELLED";
        default: return "UNKNOWN";
    }
}

inline std::string orderTypeToString(OrderType t) {
    return t == OrderType::Market ? "MARKET" : "LIMIT";
}

struct Quote {
    VenueId venueId;
    Symbol symbol;
    Price bidPrice{0.0};
    Quantity bidSize{0};
    Price askPrice{0.0};
    Quantity askSize{0};
    Timestamp timestamp;
};

struct ExecutionReport {
    OrderId orderId;
    OrderId parentOrderId;
    VenueId venueId;
    Symbol symbol;
    Side side;
    Quantity lastQty{0};
    Price lastPx{0.0};
    Quantity cumQty{0};
    Quantity leavesQty{0};
    OrderStatus status{OrderStatus::New};
    std::string text;  // reject reason etc.
    Timestamp timestamp;
};

} // namespace sor
