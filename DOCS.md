# Technical Architecture & Engineering Documentation (`DOCS.md`)

This document details the third-party libraries, ISO C++23 design choices, concurrency model, and modular repository layout of **Bloomberg Professional Terminal Simulator v3.0**.

---

## 1. Third-Party Dependencies (CMake `FetchContent`)

All dependencies are fetched automatically by [CMakeLists.txt](CMakeLists.txt) and isolated behind `SYSTEM` include directories so project targets compile cleanly under `-Wall -Wextra -Wpedantic -Werror` (GCC/Clang) and `/W4 /WX` (MSVC):

| Library | Version | License | Role |
| :--- | :--- | :--- | :--- |
| **[Dear ImGui](https://github.com/ocornut/imgui)** | `v1.91.5-docking` | MIT | High-density immediate-mode GUI, financial tables, crimson action bars, popups, and docking. |
| **[ImPlot](https://github.com/epezent/implot)** | `v0.16` | MIT | GPU-accelerated OHLC candlesticks, shaded Bollinger Bands, RSI(14), volume bars, yield curves, sparklines, and volatility smile. |
| **[GLFW](https://github.com/glfw/glfw)** | `3.4` (desktop) / Emscripten built-in (`-sUSE_GLFW=3`) | zlib/libpng | Cross-platform windowing (Win32, X11, Wayland, WebGL2 canvas) and adaptive power-saving event loop. |
| **[doctest](https://github.com/doctest/doctest)** | `v2.5.3` | MIT | Fast single-header C++ unit & concurrency test framework integrated with `CTest`. |
| **[Google Benchmark](https://github.com/google/benchmark)** | `v1.9.1` | Apache-2.0 | Reproducible micro-benchmarking for lock-free queues, Black-Scholes pricing, O(N) technicals, formatting, and parsing. |

---

## 2. ISO C++23 & Production Engineering Practices

- **Error Handling (`std::expected<T, E>` + `[[nodiscard]]`)**: Fallible operations (`SubmitEMSXOrder`, `ExportFinancialAnalysis`, `ParseBinanceTickerPrice`, `IMarketFeedClient::FetchBtcUsdSpot`) return strongly typed `std::expected` values with zero exceptions on hot paths.
- **Lock-Free Transport (`bbg::SPSCRingBuffer`)**: Power-of-two bitmasking (`std::has_single_bit`), `std::is_trivially_copyable_v<T>` enforcement, 64-byte cache-line padding (`alignas(64)`), and producer/consumer cached peer indices (`cached_read_idx_` / `cached_write_idx_`) to minimize cache-line bouncing.
- **Cooperative Shutdown**: Desktop market worker (`std::jthread`) sleeps on `std::condition_variable_any::wait_for(stoken, ...)` for sub-millisecond deterministic teardown.
- **Zero-Allocation Hot Paths**:
  - `bbg::FormatFixed` and `bbg::FormatNumberWithCommas` (`src/core/format_utils.h`) use `std::to_chars` into caller-owned stack buffers returning `std::string_view`.
  - `bbg::quant::ComputeTechnicalsInto` computes SMA(20), Bollinger Bands (20,2), SMA(50), and RSI(14) in $O(N)$ using numerically shifted sliding windows with zero steady-state allocations.
  - `OMON` option chains and volatility smile buffers are invalidated strictly by `MarketSimulator::Revision()` and slider parameter changes.
- **Thread-Safe Timestamps & Data Integrity**: `bbg::FormatLocalTimeHMS` uses `localtime_s` (Windows) and `localtime_r` (POSIX); `bbg::Crc32` provides constexpr IEEE 802.3 checksums for exported reports.
- **WebAssembly / GitHub Pages**: Under `__EMSCRIPTEN__`, `MarketSimulator` drives ticks via a frame-delta accumulator inside `UpdateUIState(dt)` (avoiding `SharedArrayBuffer`/COOP-COEP constraints) while `src/main.cpp` runs WebGL2 (`#version 300 es`) through `emscripten_set_main_loop_arg`.

---

## 3. Repository Layout

```text
TerminalSimulator/
├── .github/workflows/
│   ├── ci.yml                     # Multi-OS/compiler matrix, ASan+UBSan, TSan, Google Benchmark, clang-tidy
│   ├── pages.yml                  # Emscripten WASM build + GitHub Pages deploy (cancel-in-progress: false)
│   └── release.yml                # Tag-triggered (v*.*.*) Linux/Windows/WASM binaries + SHA256SUMS.txt
├── benchmarks/
│   └── hotpath_benchmarks.cpp     # Google Benchmark micro-benchmark suite
├── docs/assets/                   # README visual previews (F3: GP WASM, F10: QUAD)
├── src/
│   ├── main.cpp                   # Desktop OpenGL 3.3 / Emscripten WebGL2 host
│   ├── theme.{h,cpp}              # Bloomberg color palette and ImGui styling
│   ├── terminal_app.{h,cpp}       # Thin UI coordinator (~150 lines)
│   ├── core/                      # spsc_ring_buffer.h, market_types.h, format_utils.h, time_utils.h, crc32.h
│   ├── quant/                     # quant_math.h (Black-Scholes & O(N) sliding technicals)
│   ├── commands/                  # command_parser.{h,cpp} (zero-alloc routing & autocomplete catalog)
│   ├── feed/                      # market_feed_client.h, binance_feed_client.cpp (RAII WinHTTP + from_chars)
│   ├── export/                    # report_exporter.{h,cpp} (CSV/XLTP/HTML + CRC32)
│   ├── market/                    # market_data_seed.{h,cpp}, market_simulator.{h,cpp}
│   └── ui/                        # app_state.h, ui_widgets.h, chrome_bar, screen_{ussw,fa,gp,market_views,omon,port_emsx,imap_fxc,quad_ib}
├── tests/
│   └── unit_tests.cpp             # doctest suite (5 suites, 12 test cases, 267 assertions)
├── web/
│   └── shell.html                 # Fullscreen responsive WebAssembly HTML shell
├── CMakeLists.txt                 # C++23 build (bbg_core, bloomberg_terminal, bloomberg_tests, bloomberg_benchmarks)
├── CMakePresets.json              # release, benchmarks, asan, tsan presets
├── .clang-format                  # LLVM/C++23 formatting config
├── .clang-tidy                    # bugprone-*, performance-*, modernize-* (WarningsAsErrors: '*')
├── .gitattributes                 # LF/CRLF/binary hygiene
└── LICENSE                        # MIT License
```
