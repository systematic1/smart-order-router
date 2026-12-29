#pragma once

#include "Venue.hpp"
#include "Types.hpp"
#include <vector>
#include <thread>
#include <atomic>
#include <random>
#include <functional>

namespace sor {

class MarketDataSimulator {
public:
    MarketDataSimulator();
    ~MarketDataSimulator();

    void addVenue(VenuePtr venue);
    void setSymbols(const std::vector<Symbol>& symbols);

    // Start/stop quote generation thread
    void start(int updateIntervalMs = 200);
    void stop();

    // Snapshot of current best quotes across venues
    std::vector<Quote> getAllQuotes(const Symbol& symbol) const;
    Quote getBestBid(const Symbol& symbol) const;
    Quote getBestAsk(const Symbol& symbol) const;

    // Register callback for quote updates
    using QuoteCallback = std::function<void(const Quote&)>;
    void onQuoteUpdate(QuoteCallback cb);

    const std::vector<VenuePtr>& venues() const { return venues_; }

private:
    void simulationLoop(int intervalMs);
    void generateQuotes();

    std::vector<VenuePtr> venues_;
    std::vector<Symbol> symbols_;
    std::atomic<bool> running_{false};
    std::thread simThread_;
    QuoteCallback callback_;

    // Base prices for simulation
    std::map<Symbol, Price> basePrices_;
    mutable std::mutex mutex_;
    std::mt19937 rng_;
};

} // namespace sor
