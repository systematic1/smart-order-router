#pragma once

#include "Order.hpp"
#include <string>
#include <vector>
#include <functional>

namespace sor {

struct ValidationResult {
    bool passed{true};
    std::string reason;
};

class PreTradeValidator {
public:
    PreTradeValidator();

    // Configurable limits
    void setMaxOrderQuantity(Quantity maxQty);
    void setMaxNotional(double maxNotional);
    void setMinPrice(Price minPx);
    void setMaxPrice(Price maxPx);
    void setAllowedSymbols(const std::vector<Symbol>& symbols);
    void setRejectUnknownSymbols(bool reject);

    // Run all checks
    ValidationResult validate(const Order& order) const;

    // Individual checks (can be extended)
    ValidationResult checkQuantity(const Order& order) const;
    ValidationResult checkNotional(const Order& order, Price refPrice) const;
    ValidationResult checkPrice(const Order& order) const;
    ValidationResult checkSymbol(const Order& order) const;

private:
    Quantity maxOrderQty_{1'000'000};
    double maxNotional_{10'000'000.0};
    Price minPrice_{0.01};
    Price maxPrice_{100'000.0};
    std::vector<Symbol> allowedSymbols_;
    bool rejectUnknownSymbols_{false};
};

} // namespace sor
