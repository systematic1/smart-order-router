#include "Venue.hpp"
#include <random>
#include <cmath>

namespace sor {

Venue::Venue(VenueId id, std::string name, const double latencyMs, const double fillProbability)
    : id_(std::move(id))
    , name_(std::move(name))
    , latencyMs_(latencyMs)
    , fillProbability_(fillProbability)
{
}

void Venue::updateQuote(const Quote& q) {
    std::lock_guard<std::mutex> lock(quoteMutex_);
    quotes_[q.symbol] = q;
}

Quote Venue::getQuote(const Symbol& symbol) const {
    std::lock_guard<std::mutex> lock(quoteMutex_);
    const auto it = quotes_.find(symbol);
    if (it != quotes_.end())
        return it->second;

    return Quote{};
}

bool Venue::hasQuote(const Symbol& symbol) const {
    std::lock_guard<std::mutex> lock(quoteMutex_);
    return quotes_.count(symbol) > 0;
}

bool Venue::tryMatch(const Side side, const Quantity qty, const Price limitPx,
                     Quantity& filledQty, Price& fillPx) const {
    // Note: this overload is a convenience that uses any available quote.
    // Prefer the symbol-aware path used by FIXEngine for production use.
    filledQty = 0;
    fillPx = 0.0;

    if (!available_.load())
        return false;

    Quote q;
    {
        std::lock_guard<std::mutex> lock(quoteMutex_);
        if (quotes_.empty())
            return false;
        q = quotes_.begin()->second;
    }

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> dist(0.0, 1.0);
    if (dist(gen) > fillProbability_)
        return false;

    if (side == Side::Buy) {
        if (q.askSize <= 0 || q.askPrice <= 0.0)
            return false;
        if (limitPx > 0.0 && q.askPrice > limitPx)
            return false;
        filledQty = std::min(qty, q.askSize);
        fillPx = q.askPrice;
    }
    else {
        if (q.bidSize <= 0 || q.bidPrice <= 0.0)
            return false;
        if (limitPx > 0.0 && q.bidPrice < limitPx)
            return false;
        filledQty = std::min(qty, q.bidSize);
        fillPx = q.bidPrice;
    }

    return filledQty > 0;
}

} // namespace sor
