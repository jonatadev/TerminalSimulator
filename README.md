# Bloomberg Professional Terminal Simulator — Institutional C++23 Desktop & WebAssembly

<p align="center">
  <a href="https://jonatadev.github.io/TerminalSimulator/">
    <img src="https://img.shields.io/badge/Live_Demo-GitHub_Pages-00E676?style=for-the-badge&logo=githubpages&logoColor=black" alt="Live Demo" />
  </a>
  <a href="https://github.com/jonatadev/TerminalSimulator/actions/workflows/ci.yml">
    <img src="https://img.shields.io/github/actions/workflow/status/jonatadev/TerminalSimulator/ci.yml?branch=main&style=for-the-badge&label=C%2B%2B23%20CI%20%26%20Sanitizers&logo=githubactions&logoColor=white" alt="C++23 CI & Sanitizers" />
  </a>
  <a href="https://github.com/jonatadev/TerminalSimulator/actions/workflows/pages.yml">
    <img src="https://img.shields.io/github/actions/workflow/status/jonatadev/TerminalSimulator/pages.yml?branch=main&style=for-the-badge&label=WASM%20Pages&logo=webassembly&logoColor=white" alt="WASM Pages" />
  </a>
  <a href="https://github.com/jonatadev/TerminalSimulator/releases">
    <img src="https://img.shields.io/github/v/release/jonatadev/TerminalSimulator?style=for-the-badge&color=F59E24&label=Release" alt="Latest Release" />
  </a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C++-23-00599C?style=flat-square&logo=cplusplus&logoColor=white" alt="C++23" />
  <img src="https://img.shields.io/badge/WebAssembly-Emscripten%20%2B%20WebGL2-654FF0?style=flat-square&logo=webassembly&logoColor=white" alt="WebAssembly" />
  <img src="https://img.shields.io/badge/GUI-Dear%20ImGui%20%2B%20ImPlot-26A6F2?style=flat-square" alt="Dear ImGui + ImPlot" />
  <img src="https://img.shields.io/badge/CMake-3.21+-064F8C?style=flat-square&logo=cmake&logoColor=white" alt="CMake 3.21+" />
  <img src="https://img.shields.io/badge/Platforms-Windows%20%7C%20Linux%20%7C%20Web-24292F?style=flat-square" alt="Platforms" />
  <a href="LICENSE">
    <img src="https://img.shields.io/github/license/jonatadev/TerminalSimulator?style=flat-square&color=00E676" alt="MIT License" />
  </a>
  <img src="https://img.shields.io/github/last-commit/jonatadev/TerminalSimulator?style=flat-square&color=F59E24" alt="Last Commit" />
</p>

A **keyboard-first**, **cross-platform** (Windows, Linux, and WebAssembly) institutional **Bloomberg Terminal Simulator** written in **ISO C++23** and GPU-accelerated with **Dear ImGui**, **ImPlot**, **GLFW**, and **OpenGL 3.3 / WebGL2**. Engineered with a decoupled headless domain library (`bbg_core`), cache-line-padded lock-free SPSC ring buffer, zero-allocation hot paths, `std::expected` error handling, `doctest` + Sanitizers (`ASan`/`UBSan`/`TSan`), blocking `clang-tidy`, and reproducible **Google Benchmark** micro-benchmarks.

<p align="center">
  <a href="https://jonatadev.github.io/TerminalSimulator/" title="Launch Live WebAssembly Demo">
    <img src="docs/assets/terminal-gp-wasm-preview.png" alt="F3: GP Running Live in WebAssembly (WebGL2)" width="900" />
  </a>
  <br />
  <em>Click the preview above to launch the live WebAssembly/WebGL2 terminal in your browser — <code>F3: GP &lt;GO&gt;</code> (OHLC Candlesticks, Bollinger Bands, RSI(14), Volume &amp; Live US Yield Curve).</em>
</p>

> For deep technical notes on design patterns, dependencies, and repository layout, see **[DOCS.md](DOCS.md)**.

---

## Table of Contents

1. [Visual Previews & Implemented Screens (`F1`–`F10` + `IB`)](#1-visual-previews--implemented-screens-f1f10--ib)
2. [Architecture (C4 Level 3 — Component Diagram)](#2-architecture-c4-level-3--component-diagram)
3. [Micro-Benchmarks (Google Benchmark v1.9.1)](#3-micro-benchmarks-google-benchmark-v191)
4. [Building, Testing & Running](#4-building-testing--running)
5. [Running in the Browser (WebAssembly & GitHub Pages)](#5-running-in-the-browser-webassembly--github-pages)
6. [Keyboard Shortcuts & Command Reference](#6-keyboard-shortcuts--command-reference)
7. [Authors, Contributors & License](#7-authors-contributors--license)

---

## 1. Visual Previews & Implemented Screens (`F1`–`F10` + `IB`)

<p align="center">
  <a href="https://jonatadev.github.io/TerminalSimulator/" title="F10: QUAD 4-Panel Launchpad">
    <img src="docs/assets/terminal-quad-preview.png" alt="F10: QUAD 2x2 Institutional Launchpad" width="900" />
  </a>
  <br />
  <em><code>F10: QUAD &lt;GO&gt;</code> — 4-Panel (2x2) Institutional Launchpad displaying <code>USSW</code>, <code>FA</code>, <code>GP</code>, and <code>ALLQ</code> simultaneously.</em>
</p>

1. **`F1: USSW <GO>` — Swaps Markets: United States**: Live swap spreads (`2Y`–`30Y`) with green/red flash ticks, index cards (`DJIA`, `S&P 500`, `CCMP`, `BE500`), Cash Market (`LIBOR`, `Fed Funds`, `O/N Repo`, `SOFR`), Active Futures, and Swaption volatility matrix.
2. **`F2: FA <GO>` — Financial Analysis**: Multi-year fundamentals (`MCD`, `AAPL`, `NVDA`, `MSFT`, `PETR4`, `BTC`), live quote strip, `97) Output` real `.csv` / `.html` export with IEEE 802.3 CRC32 verification, Periodicity/Currency/Zoom controls, clickable metric trendline modals, and Bloomberg News (`BN` / `BFW` / `BIP`).
3. **`F3: GP <GO>` — OHLC Candlesticks & Live Yield Curve**: Custom ImPlot OHLC candlesticks, `SMA(20/50)`, shaded `Bollinger Bands (20,2)`, `RSI(14)`, Volume bars, OHLCV crosshair tooltip, and live US Treasury/Swap yield curve.
4. **`F4: ALLQ <GO>` — Level 2 Order Book & Time/Sales (`QR`)**: Market-maker depth (`NSDQ`, `ARCA`, `BATS`, `EDGX`, `NYSE`, `IEXG`, `MEMX`, `BYXX`) and real-time trade tape.
5. **`F5: WEI <GO>` — World Equity Indices**: Regional global indices monitor (Americas, EMEA, APAC).
6. **`F6: TOP <GO>` — Live News & Intelligence Desk**: Real-time wire feed with full article reader.
7. **`F7: OMON <GO>` — Options Monitor & Black-Scholes Greeks**: Revision-cached live European call/put chain (`Delta`, `Gamma`, `Vega`, `Theta`, `IV %`) and **Implied Volatility Smile (`OVDV`)**.
8. **`F8: PORT / EMSX <GO>` — Portfolio Risk & Order Execution**: Live `NAV`, Unrealized/Intraday/Realized P&L, `1D VaR (95%)`, `Sharpe Ratio`, and `EMSX` order routing ticket (`MKT`/`LMT`) with `std::expected` validation and live Execution Blotter.
9. **`F9: IMAP / FXC <GO>` — Sector Heatmap & 8x8 FX Matrix**: Interactive S&P 500 sector heatmap and live 8x8 cross-currency matrix (`USD`, `EUR`, `JPY`, `GBP`, `CHF`, `CAD`, `AUD`, `BRL`).
10. **`F10: QUAD <GO>` — 4-Panel Launchpad + `IB Chat`**: Simultaneous 2x2 workspace (`USSW`, `FA`, `GP`, `ALLQ`) plus **Instant Bloomberg (`IB`)** trader chat with automated EMSX execution alerts.

---

## 2. Architecture (C4 Level 3 — Component Diagram)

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

## 3. Micro-Benchmarks (Google Benchmark v1.9.1)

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

Reproduce locally with `CMakePresets.json`:
```bash
cmake --preset benchmarks
cmake --build --preset benchmarks
./build/benchmarks/bloomberg_benchmarks
```

---

## 4. Building, Testing & Running

### Pre-built Binaries (GitHub Releases)
Download pre-compiled archives for **Linux (`x86_64`)**, **Windows (`x86_64`)**, and **WebAssembly (`WASM/WebGL2`)** along with `SHA256SUMS.txt` from the [GitHub Releases](https://github.com/jonatadev/TerminalSimulator/releases) page.

### On Linux (Ubuntu / Debian)
```bash
sudo apt-get update && sudo apt-get install -y \
  build-essential cmake ninja-build pkg-config \
  libgl1-mesa-dev xorg-dev libxrandr-dev libxinerama-dev \
  libxcursor-dev libxi-dev libwayland-dev wayland-protocols libxkbcommon-dev

cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure -V
./build/release/bloomberg_terminal
```

### On Windows (MSYS2 UCRT64 MinGW or Visual Studio MSVC)
```powershell
# MSYS2 UCRT64 (GCC 15 / C++23)
$env:PATH = "C:\msys64\ucrt64\bin;C:\msys64\usr\bin;" + $env:PATH
cmake -B build/release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DBBG_WARNINGS_AS_ERRORS=ON
cmake --build build/release -j 8
ctest --test-dir build/release --output-on-failure -V
.\build\release\bloomberg_terminal.exe

# Or Visual Studio (MSVC)
cmake -B build-msvc -DBBG_WARNINGS_AS_ERRORS=ON
cmake --build build-msvc --config Release --parallel
ctest --test-dir build-msvc -C Release --output-on-failure -V
```

### Sanitizers (`ASan + UBSan` and `TSan`)
```bash
cmake --preset asan && cmake --build --preset asan && ctest --preset asan
cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan
```

---

## 5. Running in the Browser (WebAssembly & GitHub Pages)

TerminalSimulator compiles directly to **WebAssembly + WebGL2** via **Emscripten** with zero `SharedArrayBuffer`/COOP-COEP requirements, running natively on GitHub Pages at **https://jonatadev.github.io/TerminalSimulator/**.

### Automatic GitHub Pages Deployment
[`.github/workflows/pages.yml`](.github/workflows/pages.yml) separates `build` and `deploy` jobs (`cancel-in-progress: false`) and publishes automatically on every push to `main`.

### Local WebAssembly Build (Optional, with Emscripten SDK)
```bash
emcmake cmake -B build-web -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DBBG_WARNINGS_AS_ERRORS=ON \
  -DBBG_BUILD_TESTS=OFF
cmake --build build-web --parallel
python3 -m http.server 8080 --directory build-web
```
Then open `http://localhost:8080` in your browser.

---

## 6. Keyboard Shortcuts & Command Reference

| Shortcut / Command | Action |
| :--- | :--- |
| `F1` or `USSW` / `SWAP` | **Swaps Markets: United States** — Live 2Y–30Y matrix, Cash Market, Futures & Swaptions |
| `F2` or `FA` / `FIN` | **Financial Analysis** — Multi-year statements, Sparklines, CSV/HTML Export & News |
| `F3` or `GP` / `CHART` | **Price Chart & Yield Curve** — OHLC Candlesticks, SMA(20/50), Bollinger(20,2), RSI(14), Volume & US Curve |
| `F4` or `ALLQ` / `BOOK` | **Level 2 Order Book** — Market Maker depth (`NSDQ`, `ARCA`, `BATS`, `NYSE`, `IEXG`) & Time/Sales (`QR`) |
| `F5` or `WEI` / `INDEX` | **World Equity Indices** — Americas, EMEA, and APAC live regional monitor |
| `F6` or `TOP` / `NEWS` | **Bloomberg Live News Desk** — Headlines (`BN`/`BFW`) & full article reader |
| `F7` or `OMON` / `OPT` | **Options Monitor** — Real-time Black-Scholes chain, Greeks & Implied Volatility Smile (`OVDV`) |
| `F8` or `PORT` / `EMSX` | **Portfolio & Order Execution** — Live NAV, P&L, 1D VaR (95%), Sharpe & EMSX BUY/SELL order ticket |
| `F9` or `IMAP` / `FXC` | **Sector Heatmap & FX Matrix** — Interactive S&P 500 heatmap & 8x8 cross-currency rates |
| `F10` or `QUAD` | **4-Panel (2x2) Launchpad** — Simultaneous `USSW`, `FA`, `GP`, and `ALLQ` trading desk |
| `IB` / `CHAT` / `MSG` | Toggle the **Instant Bloomberg (`IB`)** live trader chat & EMSX execution alert drawer |
| `Ctrl+L` | Focus the top Bloomberg command line with live zero-alloc autocomplete |
| `ESC` | Clear command input, dismiss autocomplete, and close active modals |
| `AAPL US Equity OMON` | Compound command — switches active security to `AAPL` and opens `OMON <GO>` |
| `BTCUSD Curncy GP` | Compound command — switches active security to `BTC` (live Binance feed on desktop) and opens `GP <GO>` |

---

## 7. Authors, Contributors & License

- **Jonata** ([@jonatadev](https://github.com/jonatadev)) — Creator & Maintainer
- **Antigravity** (Google DeepMind) — Co-Author & Production Engineering Architecture

Licensed under the [MIT License](LICENSE).
