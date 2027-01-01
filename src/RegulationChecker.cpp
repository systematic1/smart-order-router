#include "RegulationChecker.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace sor {

RegulationChecker::RegulationChecker() {
    ruleEnabled_["PriceCollar"] = true;
    ruleEnabled_["RestrictedSymbol"] = true;
    ruleEnabled_["LiquidityTake"] = true;
    ruleEnabled_["ADVLimit"] = true;
}

void RegulationChecker::setEnabled(const bool enabled) {
    enabled_ = enabled;
}

void RegulationChecker::enableRule(const std::string& ruleName, const bool enabled) {
    ruleEnabled_[ruleName] = enabled;
}

void RegulationChecker::setPriceCollarBps(const double bps) {
    priceCollarBps_ = bps;
}

void RegulationChecker::setMaxLiquidityTakePct(const double pct) {
    maxLiquidityTakePct_ = pct;
}

void RegulationChecker::setRestrictedSymbols(const std::vector<Symbol>& symbols) {
    restrictedSymbols_ = symbols;
}

void RegulationChecker::setSymbolADV(const Symbol& symbol, const Quantity adv) {
    symbolADV_[symbol] = adv;
}

bool RegulationChecker::isRuleEnabled(const std::string& name) const {
    const auto it = ruleEnabled_.find(name);
    return it != ruleEnabled_.end() && it->second;
}

RegCheckResult RegulationChecker::check(const Order& order,
                                        const std::vector<Quote>& quotes) const {
    if (!enabled_)
        return {true, "", ""};

    auto r = checkRestrictedSymbol(order);
    if (!r.passed)
        return r;

    r = checkPriceCollar(order, quotes);
    if (!r.passed)
        return r;

    r = checkLiquidityTake(order, quotes);
    if (!r.passed)
        return r;

    r = checkADVLimit(order);
    if (!r.passed)
        return r;

    return {
        true,
        "",
        ""
    };
}

RegCheckResult RegulationChecker::checkPriceCollar(const Order& order,
                                                   const std::vector<Quote>& quotes) const {
    if (!isRuleEnabled("PriceCollar"))
        return {true, "PriceCollar", ""};

    if (order.type() != OrderType::Limit || order.limitPrice() <= 0.0) {
        return {true, "PriceCollar", ""};
    }

    if (quotes.empty())
        return {true, "PriceCollar", ""};

    // Use mid of best bid/ask as reference
    double bestBid = 0.0, bestAsk = 1e12;
    for (const auto& q : quotes) {
        if (q.bidPrice > bestBid)
            bestBid = q.bidPrice;
        if (q.askPrice > 0.0 && q.askPrice < bestAsk)
            bestAsk = q.askPrice;
    }
    if (bestBid <= 0.0 || bestAsk >= 1e12)
        return {true, "PriceCollar", ""};

    const double mid = (bestBid + bestAsk) / 2.0;
    const double collar = mid * (priceCollarBps_ / 10000.0);

    if (order.side() == Side::Buy && order.limitPrice() > mid + collar) {
        return {false, "PriceCollar",
                "Buy limit price exceeds upper collar vs NBBO mid"};
    }
    if (order.side() == Side::Sell && order.limitPrice() < mid - collar) {
        return {false, "PriceCollar",
                "Sell limit price exceeds lower collar vs NBBO mid"};
    }

    return {
        true,
        "PriceCollar",
        ""
    };
}

RegCheckResult RegulationChecker::checkRestrictedSymbol(const Order& order) const {
    if (!isRuleEnabled("RestrictedSymbol"))
        return {true, "RestrictedSymbol", ""};

    auto it = std::find(restrictedSymbols_.begin(), restrictedSymbols_.end(),
                        order.symbol());
    if (it != restrictedSymbols_.end()) {
        return {false, "RestrictedSymbol",
                "Symbol is on restricted list: " + order.symbol()};
    }

    return {
        true,
        "RestrictedSymbol",
        ""
    };
}

RegCheckResult RegulationChecker::checkLiquidityTake(const Order& order,
                                                     const std::vector<Quote>& quotes) const {
    if (!isRuleEnabled("LiquidityTake"))
        return {true, "LiquidityTake", ""};

    if (quotes.empty())
        return {true, "LiquidityTake", ""};

    Quantity available = 0;
    if (order.side() == Side::Buy) {
        for (const auto& q : quotes)
            available += q.askSize;
    }
    else {
        for (const auto& q : quotes)
            available += q.bidSize;
    }

    if (available <= 0)
        return {true, "LiquidityTake", ""};

    const double pct = static_cast<double>(order.quantity()) / static_cast<double>(available);
    if (pct > maxLiquidityTakePct_) {
        return {false, "LiquidityTake",
                "Order would take more than allowed percentage of displayed liquidity"};
    }

    return {
        true,
        "LiquidityTake",
        ""
    };
}

RegCheckResult RegulationChecker::checkADVLimit(const Order& order) const {
    if (!isRuleEnabled("ADVLimit"))
        return {true, "ADVLimit", ""};

    const auto it = symbolADV_.find(order.symbol());
    if (it == symbolADV_.end() || it->second <= 0)
        return {true, "ADVLimit", ""};

    // Simple rule: reject if order > 5% of ADV
    const auto limit = static_cast<Quantity>(it->second * 0.05);
    if (order.quantity() > limit) {
        return {false, "ADVLimit",
                "Order size exceeds 5% of average daily volume"};
    }

    return {
        true,
        "ADVLimit",
        ""
    };
}

} // namespace sor
