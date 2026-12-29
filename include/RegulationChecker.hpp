#pragma once

#include "Order.hpp"
#include "Types.hpp"
#include <string>
#include <vector>
#include <map>

namespace sor {

struct RegCheckResult {
    bool passed{true};
    std::string ruleName;
    std::string reason;
};

/**
 * Configurable regulation / compliance checks.
 * Examples modeled loosely after best-execution / market-access style rules:
 *  - Max order size relative to ADV (average daily volume) proxy
 *  - Price collar (limit price too far from NBBO)
 *  - Restricted symbol list
 *  - Short-sale related checks (simplified)
 *  - Max percentage of displayed liquidity taken
 */
class RegulationChecker {
public:
    RegulationChecker();

    // Configuration
    void setEnabled(bool enabled);
    void enableRule(const std::string& ruleName, bool enabled);
    void setPriceCollarBps(double bps);          // e.g. 500 = 5%
    void setMaxLiquidityTakePct(double pct);     // e.g. 0.25 = 25%
    void setRestrictedSymbols(const std::vector<Symbol>& symbols);
    void setSymbolADV(const Symbol& symbol, Quantity adv);

    // Run checks. quotes should be current market data for the symbol.
    RegCheckResult check(const Order& order,
                         const std::vector<Quote>& quotes) const;

    // Individual rules
    RegCheckResult checkPriceCollar(const Order& order,
                                    const std::vector<Quote>& quotes) const;
    RegCheckResult checkRestrictedSymbol(const Order& order) const;
    RegCheckResult checkLiquidityTake(const Order& order,
                                      const std::vector<Quote>& quotes) const;
    RegCheckResult checkADVLimit(const Order& order) const;

private:
    bool enabled_{true};
    std::map<std::string, bool> ruleEnabled_;
    double priceCollarBps_{500.0};      // 5%
    double maxLiquidityTakePct_{0.30};  // 30%
    std::vector<Symbol> restrictedSymbols_;
    std::map<Symbol, Quantity> symbolADV_;

    bool isRuleEnabled(const std::string& name) const;
};

} // namespace sor
