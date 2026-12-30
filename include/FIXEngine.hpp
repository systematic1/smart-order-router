#pragma once

#include "FIXMessage.hpp"
#include "Order.hpp"
#include "Venue.hpp"
#include <string>
#include <map>
#include <functional>
#include <mutex>
#include <vector>

namespace sor {

/**
 * Minimal in-process FIX "session" engine for simulation.
 * Does not open sockets; instead routes messages to registered venue handlers.
 */
class FIXEngine {
public:
    explicit FIXEngine(const std::string& senderCompId = "SOR");

    void registerVenue(const VenueId& venueId, VenuePtr venue);

    // Send a NewOrderSingle to a venue; returns the FIX message that was "sent"
    FIXMessage sendNewOrder(const Order& order, const VenueId& venueId);

    // Called by simulated venue / matching to produce ExecutionReports
    using ExecHandler = std::function<void(const ExecutionReport&)>;
    void onExecutionReport(ExecHandler handler);

    // Process an incoming FIX message (from venue simulation)
    void processIncoming(const FIXMessage& msg);

    // For logging / inspection
    const std::vector<std::string>& sentMessages() const { return sentLog_; }
    const std::vector<std::string>& receivedMessages() const { return recvLog_; }

private:
    void simulateVenueMatch(const Order& order, const VenueId& venueId,
                            const FIXMessage& nos);

    std::string senderCompId_;
    std::map<VenueId, VenuePtr> venues_;
    std::map<VenueId, int> seqNums_;
    ExecHandler execHandler_;
    mutable std::mutex mutex_;
    std::vector<std::string> sentLog_;
    std::vector<std::string> recvLog_;
    uint64_t execIdSeq_{1};
};

} // namespace sor
