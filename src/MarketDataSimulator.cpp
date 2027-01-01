#include "MarketDataSimulator.hpp"
#include <cmath>
#include <iostream>

namespace sor {

MarketDataSimulator::MarketDataSimulator()
    : rng_(std::random_device{}())
{
}

MarketDataSimulator::~MarketDataSimulator() {
    stop();
}

void MarketDataSimulator::addVenue(VenuePtr venue) {
    std::lock_guard<std::mutex> lock(mutex_);
    venues_.push_back(std::move(venue));
}

void MarketDataSimulator::setSymbols(const std::vector<Symbol>& symbols) {
    std::lock_guard<std::mutex> lock(mutex_);
    symbols_ = symbols;

    // Seed base prices
    std::uniform_real_distribution<> priceDist(50.0, 500.0);
    for (const auto& s : symbols_) {
        if (basePrices_.find(s) == basePrices_.end()) {
            basePrices_[s] = priceDist(rng_);
        }
    }
}

void MarketDataSimulator::start(const int updateIntervalMs) {
    if (running_.exchange(true))
        return;
    simThread_ = std::thread(&MarketDataSimulator::simulationLoop, this, updateIntervalMs);
}

void MarketDataSimulator::stop() {
    if (!running_.exchange(false))
        return;
    if (simThread_.joinable())
        simThread_.join();
}

void MarketDataSimulator::onQuoteUpdate(QuoteCallback cb) {
    callback_ = std::move(cb);
}

void MarketDataSimulator::simulationLoop(int intervalMs) {
    while (running_) {
        generateQuotes();
        std::this_thread::sleep_for(std::chrono::milliseconds(intervalMs));
    }
}

void MarketDataSimulator::generateQuotes() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (venues_.empty() || symbols_.empty())
        return;

    std::normal_distribution<> retDist(0.0, 0.0015); // ~0.15% move
    std::uniform_real_distribution<> spreadDist(0.01, 0.05);
    std::uniform_int_distribution<> sizeDist(100, 5000);
    std::uniform_real_distribution<> venueSkew(-0.02, 0.02);

    const auto now = std::chrono::system_clock::now();

    for (const auto& sym : symbols_) {
        Price& base = basePrices_[sym];
        base *= (1.0 + retDist(rng_));
        if (base < 1.0)
            base = 1.0;

        for (const auto& venue : venues_) {
            if (!venue->isAvailable())
                continue;

            const double skew = venueSkew(rng_);
            const Price mid = base * (1.0 + skew);
            const Price spread = spreadDist(rng_);
            const Price ask = mid + spread / 2.0;
            Price bid = mid - spread / 2.0;

            if (bid < 0.01)
                bid = 0.01;

            Quote q;
            q.venueId = venue->id();
            q.symbol = sym;
            q.bidPrice = std::round(bid * 10000.0) / 10000.0;
            q.askPrice = std::round(ask * 10000.0) / 10000.0;
            q.bidSize = sizeDist(rng_);
            q.askSize = sizeDist(rng_);
            q.timestamp = now;

            venue->updateQuote(q);

            if (callback_)
                callback_(q);
        }
    }
}

std::vector<Quote> MarketDataSimulator::getAllQuotes(const Symbol& symbol) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Quote> result;

    for (const auto& v : venues_) {
        if (v->hasQuote(symbol)) {
            result.push_back(v->getQuote(symbol));
        }
    }

    return result;
}

Quote MarketDataSimulator::getBestBid(const Symbol& symbol) const {
    const auto quotes = getAllQuotes(symbol);
    Quote best;
    best.bidPrice = -1.0;

    for (const auto& q : quotes) {
        if (q.bidPrice > best.bidPrice && q.bidSize > 0) {
            best = q;
        }
    }

    return best;
}

Quote MarketDataSimulator::getBestAsk(const Symbol& symbol) const {
    const auto quotes = getAllQuotes(symbol);
    Quote best;
    best.askPrice = 1e12;

    for (const auto& q : quotes) {
        if (q.askPrice < best.askPrice && q.askSize > 0) {
            best = q;
        }
    }

    if (best.askPrice >= 1e12)
        best.askPrice = 0.0;

    return best;
}

} // namespace sor
