#include "FIXMessage.hpp"
#include <sstream>
#include <iomanip>
#include <chrono>
#include <ctime>

namespace sor {

namespace {
std::string utcTimestamp() {
    const auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y%m%d-%H:%M:%S", &tm);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  now.time_since_epoch()) % 1000;
    std::ostringstream oss;
    oss << buf << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return oss.str();
}
} // namespace

FIXMessage::FIXMessage(const std::string& raw) {
    parse(raw);
}

void FIXMessage::set(const int tag, const std::string& value) {
    fields_[tag] = value;
}

void FIXMessage::set(const int tag, const int64_t value) {
    fields_[tag] = std::to_string(value);
}

void FIXMessage::set(const int tag, const double value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6) << value;
    fields_[tag] = oss.str();
}

std::optional<std::string> FIXMessage::get(const int tag) const {
    const auto it = fields_.find(tag);
    if (it == fields_.end())
        return std::nullopt;

    return it->second;
}

std::optional<int64_t> FIXMessage::getInt(const int tag) const {
    const auto s = get(tag);
    if (!s)
        return std::nullopt;

    try {
        return std::stoll(*s);
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<double> FIXMessage::getDouble(const int tag) const {
    const auto s = get(tag);
    if (!s)
        return std::nullopt;

    try {
        return std::stod(*s);
    } catch (...) {
        return std::nullopt;
    }
}

std::string FIXMessage::getMsgType() const {
    const auto t = get(TagMsgType);
    return t ? *t : "";
}

std::string FIXMessage::calculateChecksum(const std::string& body) const {
    unsigned sum = 0;
    for (const unsigned char c : body)
        sum += c;

    sum %= 256;
    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(3) << sum;
    return oss.str();
}

std::string FIXMessage::encode() const {
    // Build body without BeginString, BodyLength, Checksum
    std::ostringstream body;
    // MsgType first after standard header fields
    const auto itMsg = fields_.find(TagMsgType);
    if (itMsg != fields_.end()) {
        body << TagMsgType << "=" << itMsg->second << SOH;
    }

    for (const auto& [tag, val] : fields_) {
        if (tag == TagBeginString || tag == TagBodyLength ||
            tag == TagMsgType || tag == TagChecksum)
        {
            continue;
        }
        body << tag << "=" << val << SOH;
    }
    std::string bodyStr = body.str();

    std::ostringstream msg;
    msg << TagBeginString << "=FIX.4.2" << SOH;
    msg << TagBodyLength << "=" << bodyStr.size() << SOH;
    msg << bodyStr;
    std::string soFar = msg.str();
    msg << TagChecksum << "=" << calculateChecksum(soFar) << SOH;

    return msg.str();
}

bool FIXMessage::parse(const std::string& raw) {
    fields_.clear();
    size_t pos = 0;

    while (pos < raw.size()) {
        const size_t eq = raw.find('=', pos);
        if (eq == std::string::npos)
            break;

        size_t soh = raw.find(SOH, eq + 1);
        if (soh == std::string::npos)
            soh = raw.size();

        try {
            int tag = std::stoi(raw.substr(pos, eq - pos));
            const std::string val = raw.substr(eq + 1, soh - eq - 1);
            fields_[tag] = val;
        } catch (...) {
            // skip malformed
        }

        pos = soh + 1;
    }

    return !fields_.empty();
}

FIXMessage makeNewOrderSingle(const OrderId& clOrdId, const Symbol& symbol,
                              const Side side, const OrderType type, const Quantity qty,
                              const Price price, const TimeInForce tif,
                              const std::string& sender, const std::string& target,
                              const int seqNum) {
    FIXMessage m;
    m.set(FIXMessage::TagMsgType, FIXMessage::MsgNewOrderSingle);
    m.set(FIXMessage::TagSenderCompID, sender);
    m.set(FIXMessage::TagTargetCompID, target);
    m.set(FIXMessage::TagMsgSeqNum, static_cast<int64_t>(seqNum));
    m.set(FIXMessage::TagSendingTime, utcTimestamp());
    m.set(FIXMessage::TagClOrdID, clOrdId);
    m.set(FIXMessage::TagSymbol, symbol);
    m.set(FIXMessage::TagSide, static_cast<int64_t>(side == Side::Buy ? 1 : 2));
    m.set(FIXMessage::TagOrderQty, qty);
    m.set(FIXMessage::TagOrdType, static_cast<int64_t>(type == OrderType::Market ? 1 : 2));

    if (type == OrderType::Limit) {
        m.set(FIXMessage::TagPrice, price);
    }

    int64_t tifVal = 0; // Day
    switch (tif) {
        case TimeInForce::IOC: tifVal = 3; break;
        case TimeInForce::FOK: tifVal = 4; break;
        case TimeInForce::GTC: tifVal = 1; break;
        default: tifVal = 0; break;
    }

    m.set(FIXMessage::TagTimeInForce, tifVal);
    m.set(FIXMessage::TagTransactTime, utcTimestamp());

    return m;
}

FIXMessage makeExecutionReport(const ExecutionReport& er,
                               const std::string& sender, const std::string& target,
                               const int seqNum) {
    FIXMessage m;
    m.set(FIXMessage::TagMsgType, FIXMessage::MsgExecutionReport);
    m.set(FIXMessage::TagSenderCompID, sender);
    m.set(FIXMessage::TagTargetCompID, target);
    m.set(FIXMessage::TagMsgSeqNum, static_cast<int64_t>(seqNum));
    m.set(FIXMessage::TagSendingTime, utcTimestamp());
    m.set(FIXMessage::TagClOrdID, er.orderId);
    m.set(FIXMessage::TagOrderID, er.orderId);
    m.set(FIXMessage::TagExecID, "E" + er.orderId);
    m.set(FIXMessage::TagSymbol, er.symbol);
    m.set(FIXMessage::TagSide, static_cast<int64_t>(er.side == Side::Buy ? 1 : 2));
    m.set(FIXMessage::TagLastQty, er.lastQty);
    m.set(FIXMessage::TagLastPx, er.lastPx);
    m.set(FIXMessage::TagCumQty, er.cumQty);
    m.set(FIXMessage::TagLeavesQty, er.leavesQty);

    char ordStatus = '0'; // New
    switch (er.status) {
        case OrderStatus::PartiallyFilled:
            ordStatus = '1'; break;
        case OrderStatus::Filled:
            ordStatus = '2'; break;
        case OrderStatus::Cancelled:
            ordStatus = '4'; break;
        case OrderStatus::Rejected:
            ordStatus = '8'; break;
        default:
            break;
    }

    m.set(FIXMessage::TagOrdStatus, std::string(1, ordStatus));
    m.set(FIXMessage::TagExecType, std::string(1, ordStatus));

    if (!er.text.empty())
        m.set(FIXMessage::TagText, er.text);

    m.set(FIXMessage::TagTransactTime, utcTimestamp());

    return m;
}

} // namespace sor
