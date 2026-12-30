#pragma once

#include "Order.hpp"
#include "Venue.hpp"
#include "MarketDataSimulator.hpp"
#include "PreTradeValidator.hpp"
#include "RegulationChecker.hpp"
#include "TWAPGenerator.hpp"
#include "FIXEngine.hpp"
#include <memory>
#include <vector>
#include <map>
#include <mutex>
#include <functional>

namespace sor {

struct RoutingDecision {
    VenueId venueId;
    Quantity quantity;
    Price expectedPrice;
    std::string reason;
};

struct RouterConfig {
    Quantity defaultChunkSize{1000};
    Quantity minChunkSize{100};
    bool useTWAP{false};
    int twapSlices{10};
    int twapDurationSec{300};
    bool aggressiveRouting{true};  // take liquidity immediately
};

/**
 * Smart Order Router core.
 * - Accepts parent (or direct) orders
 * - Runs pre-trade validation & regulation checks
 * - Optionally generates TWAP schedule
 * - Chunks remaining quantity
 * - Selects best venue(s) based on current quotes
 * - Sends child orders via minimal FIX engine to simulated venues
 * - Tracks fills and updates parent status
 */
class SmartOrderRouter {
public:
    SmartOrderRouter(MarketDataSimulator& mds,
                     FIXEngine& fixEngine);

    void setConfig(const RouterConfig& cfg);
    void setValidator(std::shared_ptr<PreTradeValidator> v);
    void setRegChecker(std::shared_ptr<RegulationChecker> r);
    void setTWAPGenerator(std::shared_ptr<TWAPGenerator> t);

    // Submit a new order (parent or single)
    // Returns the order id and whether it was accepted
    struct SubmitResult {
        OrderId orderId;
        bool accepted{false};
        std::string message;
        OrderPtr order;
    };
    SubmitResult submitOrder(const Symbol &symbol, Side side, OrderType type,
                             Quantity quantity, Price limitPrice = 0.0,
                             TimeInForce tif = TimeInForce::Day,
                             bool useTWAP = false);

    // Process one routing / execution cycle (call periodically or on quote update)
    void process();

    // Query
    OrderPtr getOrder(const OrderId& id) const;
    std::vector<OrderPtr> getActiveOrders() const;
    std::vector<ExecutionReport> getExecutionReports() const;

    // Callbacks
    using ExecCallback = std::function<void(const ExecutionReport&)>;
    void onExecution(ExecCallback cb);

private:
    // Internal helpers
    OrderId generateOrderId();
    std::vector<RoutingDecision> decideRouting(const Order& order) const;
    void routeChild(const OrderPtr &child, const RoutingDecision &decision) const;
    void handleFill(const ExecutionReport& er);
    void updateParentFromChildren(const OrderPtr &parent);

    MarketDataSimulator& mds_;
    FIXEngine& fix_;
    RouterConfig config_;

    std::shared_ptr<PreTradeValidator> validator_;
    std::shared_ptr<RegulationChecker> regChecker_;
    std::shared_ptr<TWAPGenerator> twapGen_;

    mutable std::mutex mutex_;
    std::map<OrderId, OrderPtr> orders_;
    std::vector<ExecutionReport> reports_;
    ExecCallback execCb_;
    uint64_t orderSeq_{1};
};

} // namespace sor
