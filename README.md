# Smart Order Router (SOR)

A self-contained C++17 demonstration of a **market-order execution Smart Order Router**.

## Features

- **Order chunking** – large parent orders are split into smaller child orders of configurable size.
- **Multi-venue quote tracking** – five simulated exchange venues (NYSE, NASDAQ, ARCA, BATS, IEX) publish continuous bid/ask quotes.
- **Best-execution routing** – child orders are sent to the venue(s) showing the best price for the side.
- **Configurable pre-trade validations** – quantity, notional, price range, allowed-symbol list.
- **Regulation / compliance checks** – price collar vs. NBBO mid, restricted symbols, max % of displayed liquidity, ADV limits. Any failed check rejects the order.
- **TWAP generation** – parent orders can be scheduled into time-weighted slices with optional size randomization.
- **Minimal FIX 4.2** – NewOrderSingle and ExecutionReport messages are encoded/decoded with printable SOH (`|`) for readability. No network sockets; matching is performed in-process against the simulated venues.
- **Fully simulated** – no external market-data or exchange connections.

## Building

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

Requires CMake ≥ 3.14 and a C++17 compiler (GCC 8+, Clang 7+, MSVC 2019+).

## Running

```bash
./sor_app
```

The demo application:

1. Starts the market-data simulator.
2. Submits several example orders (chunked market, TWAP, oversized, restricted, aggressive limit, normal limit).
3. Routes children, prints execution reports and a sample of FIX messages.
4. Shows final parent/child order states.

## Project Layout

```
smart_order_router/
├── CMakeLists.txt
├── README.md
├── config/
│   └── sor_config.json          # illustrative configuration
├── include/
│   ├── Types.hpp
│   ├── Order.hpp
│   ├── Venue.hpp
│   ├── MarketDataSimulator.hpp
│   ├── PreTradeValidator.hpp
│   ├── RegulationChecker.hpp
│   ├── TWAPGenerator.hpp
│   ├── SmartOrderRouter.hpp
│   ├── FIXMessage.hpp
│   └── FIXEngine.hpp
└── src/
    ├── Order.cpp
    ├── Venue.cpp
    ├── MarketDataSimulator.cpp
    ├── PreTradeValidator.cpp
    ├── RegulationChecker.cpp
    ├── TWAPGenerator.cpp
    ├── SmartOrderRouter.cpp
    ├── FIXMessage.cpp
    ├── FIXEngine.cpp
    └── main.cpp
```

## Key Classes

| Class                 | Responsibility                                      |
|-----------------------|-----------------------------------------------------|
| `Order`               | Parent / child order state, fills, status           |
| `Venue`               | Simulated exchange with quotes and match probability|
| `MarketDataSimulator` | Background thread that evolves quotes               |
| `PreTradeValidator`   | Quantity / notional / symbol / price checks         |
| `RegulationChecker`   | Price collar, restricted list, liquidity, ADV       |
| `TWAPGenerator`       | Time-weighted slice schedule                        |
| `SmartOrderRouter`    | Orchestrates validation → chunk/TWAP → best venue   |
| `FIXMessage` / `FIXEngine` | Minimal FIX encoding and in-process “sessions” |

## Extending

- Add real TCP FIX sessions by replacing the in-process `FIXEngine::simulateVenueMatch`.
- Load `sor_config.json` at runtime (currently illustrative only).
- Implement additional regulation rules or smart-routing algorithms (VWAP, arrival-price, dark-pool preference, etc.).
- Replace the random-walk quote generator with a recorded or live feed.

## License

Provided as educational sample code. Use and modify freely.
