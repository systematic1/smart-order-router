#pragma once

#include "Order.hpp"
#include "Types.hpp"
#include <vector>
#include <chrono>

namespace sor {

struct TWAPSlice {
    Quantity quantity;
    Timestamp scheduledTime;
    int sliceIndex;
};

/**
 * Time-Weighted Average Price (TWAP) schedule generator.
 * Splits a parent order into N equal (or near-equal) slices
 * distributed evenly over a time horizon.
 */
class TWAPGenerator {
public:
    TWAPGenerator();

    // Configuration
    void setNumSlices(int n);
    void setDurationSeconds(int seconds);
    void setStartDelaySeconds(int seconds);
    void setRandomizeSliceSize(bool enable, double maxDeviationPct = 0.10);

    /**
     * Generate the schedule of child order quantities and times.
     * Does not create Order objects – only the plan.
     */
    std::vector<TWAPSlice> generate(Quantity totalQty,
                                    Timestamp startTime = std::chrono::system_clock::now()) const;

    // Convenience: create child Order objects from a parent
    std::vector<OrderPtr> createChildOrders(const Order& parent,
                                            const std::string& idPrefix = "TWAP") const;

private:
    int numSlices_{10};
    int durationSeconds_{300};   // 5 minutes default
    int startDelaySeconds_{0};
    bool randomize_{false};
    double maxDeviationPct_{0.10};
};

} // namespace sor
