#include "PreTradeValidator.hpp"
#include <algorithm>
#include <cmath>

namespace sor {

PreTradeValidator::PreTradeValidator() = default;

void PreTradeValidator::setMaxOrderQuantity(const Quantity maxQty) {
    maxOrderQty_ = maxQty;
}

void PreTradeValidator::setMaxNotional(const double maxNotional) {
    maxNotional_ = maxNotional;
}

void PreTradeValidator::setMinPrice(const Price minPx) {
    minPrice_ = minPx;
}

void PreTradeValidator::setMaxPrice(const Price maxPx) {
    maxPrice_ = maxPx;
}

void PreTradeValidator::setAllowedSymbols(const std::vector<Symbol>& symbols) {
    allowedSymbols_ = symbols;
}

void PreTradeValidator::setRejectUnknownSymbols(const bool reject) {
    rejectUnknownSymbols_ = reject;
}

ValidationResult PreTradeValidator::validate(const Order& order) const {
    auto r = checkQuantity(order);
    if (!r.passed)
        return r;

    r = checkSymbol(order);
    if (!r.passed)
        return r;

    r = checkPrice(order);
    if (!r.passed)
        return r;

    // Notional check needs a reference price; for market orders we skip or use a default
    if (order.type() == OrderType::Limit && order.limitPrice() > 0.0) {
        r = checkNotional(order, order.limitPrice());
        if (!r.passed)
            return r;
    }

    return {
        true,
        ""
    };
}

ValidationResult PreTradeValidator::checkQuantity(const Order& order) const {
    if (order.quantity() <= 0) {
        return {false, "Order quantity must be positive"};
    }
    if (order.quantity() > maxOrderQty_) {
        return {false, "Order quantity exceeds maximum allowed (" +
                       std::to_string(maxOrderQty_) + ")"};
    }

    return {
        true,
        ""
    };
}

ValidationResult PreTradeValidator::checkNotional(const Order& order, const Price refPrice) const {
    const double notional = std::abs(refPrice * static_cast<double>(order.quantity()));
    if (notional > maxNotional_) {
        return {
            false,
            "Order notional exceeds maximum allowed"
        };
    }

    return {
        true,
        ""
    };
}

ValidationResult PreTradeValidator::checkPrice(const Order& order) const {
    if (order.type() == OrderType::Limit) {
        if (order.limitPrice() < minPrice_ || order.limitPrice() > maxPrice_) {
            return {
                false,
                "Limit price outside allowed range"
            };
        }
    }

    return {
        true,
        ""
    };
}

ValidationResult PreTradeValidator::checkSymbol(const Order& order) const {
    if (!rejectUnknownSymbols_ || allowedSymbols_.empty()) {
        return {
            true,
            ""
        };
    }

    auto it = std::find(allowedSymbols_.begin(),
        allowedSymbols_.end(), order.symbol());
    if (it == allowedSymbols_.end()) {
        return {
            false,
            "Symbol not in allowed list: " + order.symbol()
        };
    }
    return {
        true,
        ""
    };
}

} // namespace sor
