# Bloomberg Professional Terminal Simulator (C++23 / ImGui / ImPlot / OpenGL3 / WebAssembly)

[![CI](https://github.com/jonatadev/TerminalSimulator/actions/workflows/ci.yml/badge.svg)](https://github.com/jonatadev/TerminalSimulator/actions/workflows/ci.yml)
[![GitHub Pages (WASM)](https://github.com/jonatadev/TerminalSimulator/actions/workflows/pages.yml/badge.svg)](https://jonatadev.github.io/TerminalSimulator/)
[![C++23](https://img.shields.io/badge/C%2B%2B-23-00599C?logo=cplusplus)](https://en.cppreference.com/w/cpp/23)
[![License: MIT](https://img.shields.io/badge/License-MIT-F59E24.svg)](LICENSE)

A cross-platform institutional **Bloomberg Terminal Simulator** written in **ISO C++23** and GPU-accelerated with **Dear ImGui**, **ImPlot**, **GLFW**, and **OpenGL 3.3 / WebGL2**. Built with a decoupled headless domain engine (`bbg_core`), lock-free SPSC market tick transport, zero-allocation hot paths, `std::expected` error handling, `doctest` + Sanitizers (`ASan`/`UBSan`/`TSan`), `clang-tidy`, and reproducible **Google Benchmark** micro-benchmarks.

> **Live Browser Demo (WebAssembly + WebGL2):** [**Launch TerminalSimulator on GitHub Pages**](https://jonatadev.github.io/TerminalSimulator/)
>
> For deep technical notes on design patterns and dependencies, see **[DOCS.md](DOCS.md)**.

---

## Visual Preview

### `F3: GP <GO>` — OHLC Candlesticks, Bollinger Bands, RSI(14), Volume & Live US Yield Curve (Running in Browser via WebAssembly / WebGL2)
![F3 GP Live WebAssembly Preview](docs/assets/terminal-gp-wasm-preview.png)

### `F10: QUAD <GO>` — 4-Panel (2x2) Institutional Launchpad (`USSW` / `FA` / `GP` / `ALLQ`)
![F10 QUAD Launchpad Preview](docs/assets/terminal-quad-preview.png)

---

## Architecture (C4 Level 3 — Component Diagram)

```mermaid
flowchart TB
    subgraph Host["Platform Host (Desktop OpenGL 3.3 / Emscripten WebGL2)"]
        Main["src/main.cpp\nGLFW Event Loop / emscripten_set_main_loop"]
        Theme["src/theme.{h,cpp}\nBloomberg Color Palette & ImGui Style"]
    end

    subgraph UI["Modular UI Layer (src/ui/ — namespace bbg::ui)"]
        App["TerminalApp Coordinator\nsrc/terminal_app.{h,cpp}"]
        State["AppState Structs\nsrc/ui/app_state.h"]
        Chrome["Chrome & Command Bar\nsrc/ui/chrome_bar.{h,cpp}"]
        Views["10 Screen Views (F1–F10 + IB)\nUSSW | FA | GP | ALLQ | WEI | TOP | OMON | PORT | IMAP | QUAD"]
    end

    subgraph Core["Headless Domain Engine (bbg_core — Zero GUI Dependencies)"]
        Cmd["Command Parser\nsrc/commands/command_parser.{h,cpp}"]
        Sim["MarketSimulator\nsrc/market/market_simulator.{h,cpp}"]
        Seed["Market Data Seed\nsrc/market/market_data_seed.{h,cpp}"]
        SPSC["Lock-Free SPSCRingBuffer\nsrc/core/spsc_ring_buffer.h"]
        Quant["QuantMath (Black-Scholes & O(N) Technicals)\nsrc/quant/quant_math.h"]
        Fmt["Zero-Alloc Formatters & CRC32\nsrc/core/format_utils.h | crc32.h | time_utils.h"]
        Feed["IMarketFeedClient (WinHTTP / Mock)\nsrc/feed/binance_feed_client.cpp"]
        Export["ReportExporter (CSV / XLTP / HTML + CRC32)\nsrc/export/report_exporter.{h,cpp}"]
    end

    Ext["Binance Public REST API\n(BTCUSDT Spot HTTPS)"]
    Disk["Local Filesystem\n(exports/*.csv, *.html)"]

    Main --> App
    Main --> Theme
    App --> State
    App --> Chrome
    App --> Views
    Chrome --> Cmd
    Views --> Sim
    Views --> Fmt
    App --> Export
    Sim --> Seed
    Sim --> SPSC
    Sim --> Quant
    Sim --> Feed
    Feed -.-> Ext
    Export -.-> Disk
```

---

## Implemented Screens & Functions (`F1`–`F10` + `IB Chat`)

1. **`F1: USSW <GO>` — Swaps Markets: United States**: Live swap spreads (`2Y`–`30Y`) with green/red flash ticks, index cards (`DJIA`, `S&P 500`, `CCMP`, `BE500`), Cash Market (`LIBOR`, `Fed Funds`, `O/N Repo`, `SOFR`), Active Futures, and Swaption volatility matrix.
2. **`F2: FA <GO>` — Financial Analysis**: Multi-year fundamentals (`MCD`, `AAPL`, `NVDA`, `MSFT`, `PETR4`, `BTC`), live quote strip, `97) Output` real `.csv` / `.html` export with CRC32 integrity verification, Periodicity/Currency/Zoom controls, clickable metric trendline modals, and Bloomberg News (`BN` / `BFW` / `BIP`).
3. **`F3: GP <GO>` — OHLC Candlesticks & Live Yield Curve**: Custom ImPlot OHLC candlesticks, `SMA(20/50)`, shaded `Bollinger Bands (20,2)`, `RSI(14)`, Volume bars, OHLCV crosshair tooltip, and live US Treasury/Swap yield curve.
4. **`F4: ALLQ <GO>` — Level 2 Order Book & Time/Sales (`QR`)**: Market-maker depth (`NSDQ`, `ARCA`, `BATS`, `EDGX`, `NYSE`, `IEXG`, `MEMX`, `BYXX`) and real-time trade tape.
5. **`F5: WEI <GO>` — World Equity Indices**: Regional global indices monitor (Americas, EMEA, APAC).
6. **`F6: TOP <GO>` — Live News & Intelligence Desk**: Real-time wire feed with full article reader.
7. **`F7: OMON <GO>` — Options Monitor & Black-Scholes Greeks**: Revision-cached live European call/put chain (`Delta`, `Gamma`, `Vega`, `Theta`, `IV %`) and **Implied Volatility Smile (`OVDV`)**.
8. **`F8: PORT / EMSX <GO>` — Portfolio Risk & Order Execution**: Live `NAV`, Unrealized/Intraday/Realized P&L, `1D VaR (95%)`, `Sharpe Ratio`, and `EMSX` order routing ticket (`MKT`/`LMT`) with `std::expected` validation and live Execution Blotter.
9. **`F9: IMAP / FXC <GO>` — Sector Heatmap & 8x8 FX Matrix**: Interactive S&P 500 sector heatmap and live 8x8 cross-currency matrix (`USD`, `EUR`, `JPY`, `GBP`, `CHF`, `CAD`, `AUD`, `BRL`).
10. **`F10: QUAD <GO>` — 4-Panel Launchpad + `IB Chat`**: Simultaneous 2x2 workspace (`USSW`, `FA`, `GP`, `ALLQ`) plus **Instant Bloomberg (`IB`)** trader chat with automated EMSX execution alerts.

---

## Micro-Benchmarks (Google Benchmark v1.9.1)

Measured in `Release` (`-O3`, C++23, GCC 15.2.0, 8x 1.8 GHz x86_64):

| Benchmark | Hot Path | Wall Time | CPU Time | Throughput |
| :--- | :--- | ---: | ---: | ---: |
| `BM_SPSCRingBuffer_PushPop` | Lock-free SPSC ring buffer push + pop | `10.0 ns` | `10.5 ns` | `95.6M ops/s` |
| `BM_FormatFixed_ToChars` | Zero-alloc `std::to_chars` fixed formatter | `170 ns` | `140 ns` | `7.17M ops/s` |
| `BM_CommandParser_Route` | Zero-alloc case-insensitive command router | `197 ns` | `157 ns` | `6.37M ops/s` |
| `BM_BinanceJsonParser_FromChars` | Zero-alloc `std::from_chars` JSON ticker parse | `219 ns` | `192 ns` | `5.21M ops/s` |
| `BM_BlackScholes_SingleOption` | European option price + 5 Greeks | `227 ns` | `234 ns` | `4.28M opts/s` |
| `BM_FormatNumberWithCommas_ToChars` | Zero-alloc thousands-separated formatter | `242 ns` | `253 ns` | `3.95M ops/s` |
| `BM_Technicals_SlidingWindow/90` | O(N) SMA20/50 + Bollinger + RSI14 (90D) | `2.68 us` | `2.44 us` | `36.9M pts/s` |
| `BM_BlackScholes_OptionChain13` | Full 13-strike chain + volatility smile | `3.76 us` | `3.66 us` | `3.55M opts/s` |
| `BM_Crc32_4KB` | IEEE 802.3 CRC32 over 4 KB export payload | `16.7 us` | `15.6 us` | `251 MiB/s` |
| `BM_Technicals_SlidingWindow/1000` | O(N) SMA20/50 + Bollinger + RSI14 (1000D) | `29.9 us` | `31.1 us` | `32.1M pts/s` |

Reproduce locally:
```bash
cmake --preset benchmarks
cmake --build --preset benchmarks
./build/benchmarks/bloomberg_benchmarks
```

---

## Build, Test & Sanitize

### Prerequisites
- CMake `>= 3.21` and a C++23 compiler (GCC 13+, Clang 17+, MSVC 19.38+, or Emscripten 4.0+).
- Linux desktop builds require OpenGL/X11/Wayland headers:
  ```bash
  sudo apt-get update && sudo apt-get install -y \
    build-essential cmake ninja-build pkg-config \
    libgl1-mesa-dev xorg-dev libxrandr-dev libxinerama-dev \
    libxcursor-dev libxi-dev libwayland-dev wayland-protocols libxkbcommon-dev
  ```

### Standard Release Build & Unit Tests (`doctest` + `CTest`)
```bash
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure -V
./build/release/bloomberg_terminal
```

### Sanitizers (`ASan + UBSan` and `TSan`)
```bash
cmake --preset asan && cmake --build --preset asan && ctest --preset asan
cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan
```

### WebAssembly Build (Emscripten)
```bash
emcmake cmake -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release -DBBG_WARNINGS_AS_ERRORS=ON -DBBG_BUILD_TESTS=OFF
cmake --build build-web --parallel
# Serve build-web/index.html via any static HTTP server
```

---

## Authors & Contributors

- **Jonata** ([@jonatadev](https://github.com/jonatadev)) — Creator & Maintainer
- **Antigravity** (Google DeepMind) — Co-Author & Production Engineering Architecture

## License

Licensed under the [MIT License](LICENSE).
