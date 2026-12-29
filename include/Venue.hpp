#pragma once

#include "Types.hpp"
#include <string>
#include <mutex>
#include <atomic>
#include <memory>
#include <map>

namespace sor {

class Venue {
public:
    Venue(VenueId id, std::string name, double latencyMs = 5.0,
          double fillProbability = 0.95);

    const VenueId& id() const { return id_; }
    const std::string& name() const { return name_; }
    double latencyMs() const { return latencyMs_; }
    double fillProbability() const { return fillProbability_; }
    bool isAvailable() const { return available_.load(); }

    void setAvailable(bool avail) { available_.store(avail); }

    // Quote management
    void updateQuote(const Quote& q);
    Quote getQuote(const Symbol& symbol) const;
    bool hasQuote(const Symbol& symbol) const;

    // Simulated matching (very simple)
    // Returns true if fill occurred, and fills qty/px
    bool tryMatch(Side side, Quantity qty, Price limitPx,
                  Quantity& filledQty, Price& fillPx) const;

private:
    VenueId id_;
    std::string name_;
    double latencyMs_;
    double fillProbability_;
    std::atomic<bool> available_{true};

    mutable std::mutex quoteMutex_;
    std::map<Symbol, Quote> quotes_;
};

using VenuePtr = std::shared_ptr<Venue>;

} // namespace sor
