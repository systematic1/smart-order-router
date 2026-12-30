#include "TWAPGenerator.hpp"
#include <random>
#include <algorithm>
#include <cmath>

namespace sor {

TWAPGenerator::TWAPGenerator() = default;

void TWAPGenerator::setNumSlices(const int n) {
    numSlices_ = std::max(1, n);
}

void TWAPGenerator::setDurationSeconds(const int seconds) {
    durationSeconds_ = std::max(1, seconds);
}

void TWAPGenerator::setStartDelaySeconds(const int seconds) {
    startDelaySeconds_ = std::max(0, seconds);
}

void TWAPGenerator::setRandomizeSliceSize(const bool enable, const double maxDeviationPct) {
    randomize_ = enable;
    maxDeviationPct_ = std::clamp(maxDeviationPct, 0.0, 0.5);
}

std::vector<TWAPSlice> TWAPGenerator::generate(const Quantity totalQty,
                                               const Timestamp startTime) const {
    std::vector<TWAPSlice> slices;
    if (totalQty <= 0 || numSlices_ <= 0)
        return slices;

    const auto base = startTime + std::chrono::seconds(startDelaySeconds_);
    const double intervalSec = static_cast<double>(durationSeconds_) / numSlices_;

    const Quantity baseSlice = totalQty / numSlices_;
    const Quantity remainder = totalQty % numSlices_;

    std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<> devDist(-maxDeviationPct_, maxDeviationPct_);

    Quantity allocated = 0;
    for (int i = 0; i < numSlices_; ++i) {
        Quantity qty = baseSlice + (i < remainder ? 1 : 0);

        if (randomize_ && i < numSlices_ - 1) {
            const double factor = 1.0 + devDist(rng);
            auto adjusted = static_cast<Quantity>(std::round(static_cast<double>(qty) * factor));
            adjusted = std::max(Quantity{1}, adjusted);

            // keep remaining feasible
            const Quantity remainingAfter = totalQty - allocated - adjusted;
            const int left = numSlices_ - i - 1;
            if (left > 0 && remainingAfter < left) {
                adjusted = totalQty - allocated - left;
            }
            qty = adjusted;
        }

        if (i == numSlices_ - 1) {
            qty = totalQty - allocated; // absorb remainder
        }

        if (qty <= 0)
            continue;

        TWAPSlice s;
        s.quantity = qty;
        s.sliceIndex = i;
        s.scheduledTime = base + std::chrono::milliseconds(
            static_cast<int64_t>(i * intervalSec * 1000.0));
        slices.push_back(s);
        allocated += qty;
    }

    return slices;
}

std::vector<OrderPtr> TWAPGenerator::createChildOrders(const Order& parent,
                                                       const std::string& idPrefix) const {
    const auto schedule = generate(parent.quantity());
    std::vector<OrderPtr> children;
    int idx = 0;

    for (const auto& slice : schedule) {
        OrderId cid = idPrefix + "-" + parent.id() + "-" + std::to_string(idx++);
        auto child = std::make_shared<Order>(
            cid, parent.symbol(), parent.side(), parent.type(),
            slice.quantity, parent.limitPrice(), parent.tif());
        child->setParentId(parent.id());
        children.push_back(child);
    }

    return children;
}

} // namespace sor
