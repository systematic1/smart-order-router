#include "SmartOrderRouter.hpp"
#include "MarketDataSimulator.hpp"
#include "FIXEngine.hpp"
#include "PreTradeValidator.hpp"
#include "RegulationChecker.hpp"
#include "TWAPGenerator.hpp"

#include <iostream>
#include <thread>
#include <chrono>
#include <iomanip>
#include <vector>
#include <string>

using namespace sor;

void printBanner() {
    std::cout << "\n"
              << "============================================================\n"
              << "  Smart Order Router (SOR) - Simulated Market Execution\n"
              << "  Features: Chunking | TWAP | Best Venue | Pre-Trade | Regs\n"
              << "            Minimal FIX 4.2 | Multi-Venue Quote Simulation\n"
              << "============================================================\n\n";
}

void printQuotes(const MarketDataSimulator& mds, const Symbol& sym) {
    const auto quotes = mds.getAllQuotes(sym);

    std::cout << "  Quotes for " << sym << ":\n";
    std::cout << "  " << std::left
              << std::setw(10) << "Venue"
              << std::setw(12) << "BidSize"
              << std::setw(12) << "BidPx"
              << std::setw(12) << "AskPx"
              << std::setw(12) << "AskSize" << "\n";
    std::cout << "  " << std::string(58, '-') << "\n";

    for (const auto& q : quotes) {
        std::cout << "  " << std::left
                  << std::setw(10) << q.venueId
                  << std::setw(12) << q.bidSize
                  << std::fixed << std::setprecision(4)
                  << std::setw(12) << q.bidPrice
                  << std::setw(12) << q.askPrice
                  << std::setw(12) << q.askSize << "\n";
    }

    const auto bb = mds.getBestBid(sym);
    const auto ba = mds.getBestAsk(sym);
    std::cout << "  Best Bid: " << bb.bidPrice << " @ " << bb.venueId
              << "   Best Ask: " << ba.askPrice << " @ " << ba.venueId << "\n\n";
}

int main() {
    printBanner();

    // ------------------------------------------------------------------
    // 1. Create simulated venues
    // ------------------------------------------------------------------
    auto venueNYSE = std::make_shared<Venue>("NYSE", "New York Stock Exchange", 2.0, 0.92);
    auto venueNASDAQ = std::make_shared<Venue>("NASDAQ", "NASDAQ", 1.5, 0.95);
    auto venueARCA = std::make_shared<Venue>("ARCA", "NYSE Arca", 3.0, 0.90);
    auto venueBATS = std::make_shared<Venue>("BATS", "Cboe BZX", 1.0, 0.93);
    auto venueIEX = std::make_shared<Venue>("IEX", "Investors Exchange", 4.0, 0.88);

    // ------------------------------------------------------------------
    // 2. Market data simulator
    // ------------------------------------------------------------------
    MarketDataSimulator mds;
    mds.addVenue(venueNYSE);
    mds.addVenue(venueNASDAQ);
    mds.addVenue(venueARCA);
    mds.addVenue(venueBATS);
    mds.addVenue(venueIEX);

    std::vector<Symbol> symbols = {"AAPL", "MSFT", "GOOG", "AMZN", "TSLA"};
    mds.setSymbols(symbols);
    mds.start(150); // update every 150 ms

    // Let quotes populate
    std::this_thread::sleep_for(std::chrono::milliseconds(400));

    // ------------------------------------------------------------------
    // 3. FIX engine
    // ------------------------------------------------------------------
    FIXEngine fix("SOR_CLIENT");
    fix.registerVenue("NYSE", venueNYSE);
    fix.registerVenue("NASDAQ", venueNASDAQ);
    fix.registerVenue("ARCA", venueARCA);
    fix.registerVenue("BATS", venueBATS);
    fix.registerVenue("IEX", venueIEX);

    // ------------------------------------------------------------------
    // 4. Router + validators + TWAP
    // ------------------------------------------------------------------
    SmartOrderRouter router(mds, fix);

    RouterConfig cfg;
    cfg.defaultChunkSize = 500;
    cfg.minChunkSize = 100;
    cfg.useTWAP = false;
    cfg.twapSlices = 5;
    cfg.twapDurationSec = 10; // short for demo
    cfg.aggressiveRouting = true;
    router.setConfig(cfg);

    auto validator = std::make_shared<PreTradeValidator>();
    validator->setMaxOrderQuantity(100000);
    validator->setMaxNotional(5'000'000.0);
    validator->setAllowedSymbols(symbols);
    validator->setRejectUnknownSymbols(true);
    router.setValidator(validator);

    auto reg = std::make_shared<RegulationChecker>();
    reg->setPriceCollarBps(300.0);          // 3%
    reg->setMaxLiquidityTakePct(0.40);      // 40%
    reg->setRestrictedSymbols({"RESTRICTED"});
    reg->setSymbolADV("AAPL", 50'000'000);
    reg->setSymbolADV("MSFT", 30'000'000);
    router.setRegChecker(reg);

    auto twap = std::make_shared<TWAPGenerator>();
    twap->setNumSlices(5);
    twap->setDurationSeconds(8);
    twap->setRandomizeSliceSize(true, 0.08);
    router.setTWAPGenerator(twap);

    // Execution callback
    router.onExecution([](const ExecutionReport& er) {
        std::cout << "  [EXEC] " << er.orderId
                  << " venue=" << er.venueId
                  << " lastQty=" << er.lastQty
                  << " lastPx=" << std::fixed << std::setprecision(4) << er.lastPx
                  << " cum=" << er.cumQty
                  << " leaves=" << er.leavesQty
                  << " status=" << statusToString(er.status)
                  << (er.text.empty() ? "" : " (" + er.text + ")")
                  << "\n";
    });

    // ------------------------------------------------------------------
    // Demo scenarios
    // ------------------------------------------------------------------
    std::cout << ">>> Current market snapshot\n";
    printQuotes(mds, "AAPL");

    // --- Scenario 1: Simple market order with chunking ---
    std::cout << ">>> Scenario 1: Market BUY 2,500 AAPL (chunked)\n";
    auto r1 = router.submitOrder("AAPL", Side::Buy, OrderType::Market, 2500);
    std::cout << "  Submit: " << r1.message << "  id=" << r1.orderId << "\n";
    if (r1.order) std::cout << "  " << r1.order->toString() << "\n";

    // Process a few times to route children
    for (int i = 0; i < 6; ++i) {
        router.process();
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
    }
    std::cout << "\n";

    // --- Scenario 2: TWAP order ---
    std::cout << ">>> Scenario 2: TWAP SELL 3,000 MSFT (5 slices)\n";
    auto r2 = router.submitOrder("MSFT", Side::Sell, OrderType::Market, 3000,
                                 0.0, TimeInForce::Day, /*useTWAP=*/true);
    std::cout << "  Submit: " << r2.message << "  id=" << r2.orderId << "\n";
    if (r2.order) {
        std::cout << "  Parent: " << r2.order->toString() << "\n";
        for (const auto& c : r2.order->children()) {
            std::cout << "    Child: " << c->toString() << "\n";
        }
    }
    for (int i = 0; i < 10; ++i) {
        router.process();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::cout << "\n";

    // --- Scenario 3: Pre-trade rejection (too large) ---
    std::cout << ">>> Scenario 3: Oversized order (should reject)\n";
    auto r3 = router.submitOrder("GOOG", Side::Buy, OrderType::Market, 500000);
    std::cout << "  Submit: " << r3.message << "\n";
    if (r3.order) std::cout << "  " << r3.order->toString() << "\n\n";

    // --- Scenario 4: Restricted symbol ---
    std::cout << ">>> Scenario 4: Restricted symbol (should reject)\n";
    auto r4 = router.submitOrder("RESTRICTED", Side::Buy, OrderType::Market, 100);
    std::cout << "  Submit: " << r4.message << "\n";
    if (r4.order) std::cout << "  " << r4.order->toString() << "\n\n";

    // --- Scenario 5: Limit order with price collar risk ---
    std::cout << ">>> Scenario 5: Aggressive limit BUY AAPL (possible collar reject)\n";
    auto ba = mds.getBestAsk("AAPL");
    Price aggressive = ba.askPrice * 1.10; // 10% through the market
    auto r5 = router.submitOrder("AAPL", Side::Buy, OrderType::Limit, 200, aggressive);
    std::cout << "  LimitPx=" << aggressive << "  Submit: " << r5.message << "\n";
    if (r5.order) std::cout << "  " << r5.order->toString() << "\n\n";

    // --- Scenario 6: Normal limit order ---
    std::cout << ">>> Scenario 6: Reasonable limit BUY 800 TSLA\n";
    auto baT = mds.getBestAsk("TSLA");
    Price goodLimit = baT.askPrice * 1.005;
    auto r6 = router.submitOrder("TSLA", Side::Buy, OrderType::Limit, 800, goodLimit);
    std::cout << "  LimitPx=" << goodLimit << "  Submit: " << r6.message << "\n";
    for (int i = 0; i < 5; ++i) {
        router.process();
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
    }
    std::cout << "\n";

    // ------------------------------------------------------------------
    // Summary
    // ------------------------------------------------------------------
    std::cout << ">>> Final order states\n";
    for (const auto& id : {r1.orderId, r2.orderId, r3.orderId, r4.orderId,
                           r5.orderId, r6.orderId}) {
        auto o = router.getOrder(id);
        if (o)
            std::cout << "  " << o->toString() << "\n";
    }

    std::cout << "\n>>> Sample FIX messages sent (first 3):\n";
    const auto& sent = fix.sentMessages();
    for (size_t i = 0; i < std::min(sent.size(), size_t{3}); ++i) {
        std::cout << "  " << sent[i] << "\n";
    }

    std::cout << "\n>>> Execution reports received: "
              << router.getExecutionReports().size() << "\n";

    // Cleanup
    mds.stop();
    std::cout << "\nSimulation complete. Goodbye.\n";

    return 0;
}
