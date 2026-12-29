#pragma once

#include "Types.hpp"
#include <string>
#include <map>
#include <vector>
#include <optional>

namespace sor {

/**
 * Minimal FIX 4.2 style message.
 * Tag=Value pairs separated by SOH (0x01). We use '|' for readability in logs.
 * Only the tags needed for NewOrderSingle, ExecutionReport, Quote, etc.
 */
class FIXMessage {
public:
    static constexpr char SOH = '|';  // use printable delimiter for simulation

    FIXMessage() = default;
    explicit FIXMessage(const std::string& raw);

    void set(int tag, const std::string& value);
    void set(int tag, int64_t value);
    void set(int tag, double value);

    std::optional<std::string> get(int tag) const;
    std::optional<int64_t> getInt(int tag) const;
    std::optional<double> getDouble(int tag) const;

    std::string getMsgType() const;
    std::string encode() const;
    bool parse(const std::string& raw);

    // Common tags
    static constexpr int TagBeginString   = 8;
    static constexpr int TagBodyLength    = 9;
    static constexpr int TagMsgType       = 35;
    static constexpr int TagSenderCompID  = 49;
    static constexpr int TagTargetCompID  = 56;
    static constexpr int TagMsgSeqNum     = 34;
    static constexpr int TagSendingTime   = 52;
    static constexpr int TagChecksum      = 10;

    // Order related
    static constexpr int TagClOrdID       = 11;
    static constexpr int TagOrigClOrdID   = 41;
    static constexpr int TagOrderID       = 37;
    static constexpr int TagExecID        = 17;
    static constexpr int TagExecType      = 150;
    static constexpr int TagOrdStatus     = 39;
    static constexpr int TagSymbol        = 55;
    static constexpr int TagSide          = 54;   // 1=Buy, 2=Sell
    static constexpr int TagOrderQty      = 38;
    static constexpr int TagOrdType       = 40;   // 1=Market, 2=Limit
    static constexpr int TagPrice         = 44;
    static constexpr int TagTimeInForce   = 59;
    static constexpr int TagLastQty       = 32;
    static constexpr int TagLastPx        = 31;
    static constexpr int TagCumQty        = 14;
    static constexpr int TagLeavesQty     = 151;
    static constexpr int TagText          = 58;
    static constexpr int TagTransactTime  = 60;

    // Quote
    static constexpr int TagBidPx         = 132;
    static constexpr int TagOfferPx       = 133;
    static constexpr int TagBidSize       = 134;
    static constexpr int TagOfferSize     = 135;

    // MsgTypes
    static constexpr const char* MsgNewOrderSingle = "D";
    static constexpr const char* MsgExecutionReport = "8";
    static constexpr const char* MsgQuote = "S";
    static constexpr const char* MsgHeartbeat = "0";
    static constexpr const char* MsgLogon = "A";
    static constexpr const char* MsgReject = "3";

private:
    std::map<int, std::string> fields_;
    std::string calculateChecksum(const std::string& body) const;
};

// Helpers to build common messages
FIXMessage makeNewOrderSingle(const OrderId& clOrdId, const Symbol& symbol,
                              Side side, OrderType type, Quantity qty,
                              Price price, TimeInForce tif,
                              const std::string& sender, const std::string& target,
                              int seqNum);

FIXMessage makeExecutionReport(const ExecutionReport& er,
                               const std::string& sender, const std::string& target,
                               int seqNum);

} // namespace sor
