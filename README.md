# Bloomberg Professional Terminal Clone v3.0 (C++20 / ImGui / ImPlot / OpenGL3)

Aplicação desktop institucional multiplataforma (**Windows** e **Linux**) escrita em **C++20 moderno**, seguindo as **[ISO C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines)** e acelerada por GPU (**Dear ImGui + ImPlot + GLFW + OpenGL 3.3**). Replica fielmente o visual, a paleta de cores, a tipografia monoespaçada e as ferramentas quantitativas do **Bloomberg Terminal**.

> Consulte também a **[Documentação Completa de Bibliotecas e Arquitetura (`DOCS.md`)](file:///e:/Imagens/CodeSignal/CV/Google%20Antigravity/TerminalCopy/DOCS.md)**.

---

## Bibliotecas Utilizadas

| Biblioteca | Versão | Finalidade |
| :--- | :--- | :--- |
| **Dear ImGui** | `v1.91.5-docking` | Interface gráfica Immediate-Mode de alta densidade, tabelas financeiras, menus vermelhos, popups e *Docking*. |
| **ImPlot** | `v0.16` | Gráficos financeiros acelerados por GPU: Candlesticks OHLC, Bandas de Bollinger, RSI(14), Volume, Curva de Juros US Swaps, Sparklines e *Volatility Smile*. |
| **GLFW** | `3.4` | Gerenciamento multiplataforma de janelas (Win32 / X11 / Wayland), contexto OpenGL 3.3 e loop de eventos com economia de CPU/GPU (`glfwWaitEventsTimeout`). |
| **OpenGL 3.3 Core** | Nativo OS | Renderização por hardware de baixa latência. |
| **WinHTTP** | Nativo Windows | Feed HTTPS em tempo real buscando cotações spot de `BTCUSDT` na API pública da Binance em background. |
| **C++20 Standard Library** | ISO C++20 | `std::jthread`, `std::stop_token`, `std::atomic` (fila Lock-Free SPSC alinhada em `alignas(64)`), `std::span`, `std::string_view`, `<numbers>`, `<filesystem>`. |

---

## As 10 Telas e Funções Implementadas (`F1` a `F10` + `IB Chat`)

1. **`F1: USSW <GO>` — Swaps Markets: United States**
   - Réplica exata da tela de Swaps americanos: barra vermelha `97) Regions` / `98) Settings`, matrizes `GV Ask/Chg`, `Swp/Govt`, `Swap Mid`, `FNMA`, `FHLMC` (`2Y` a `30Y`) com **flash verde/vermelho em tempo real**, 4 cartões de índices (`DJIA`, `S&P 500`, `CCMP`, `BE500`), `Cash Market` (`LIBOR`, `Fed Funds`, `O/N Repo`, `SOFR`), `Active Futures` e matriz `Swaption`.
2. **`F2: FA <GO>` — Financial Analysis + Bloomberg News**
   - Réplica exata da tela de Análise Financeira (`MCD`, `AAPL`, `NVDA`, `MSFT`, `PETR4`, `BTC`): faixa de cotação ao vivo, menu vermelho `97) Output` (**com exportação real para `.csv` e `.html`** na pasta `exports/`), filtros `Periodicity` e `Currency` (`USD`, `EUR`, `BRL`), controle de `Zoom` (`75%`–`140%`), **ícones azuis `[||]` clicáveis que abrem o gráfico histórico da métrica**, e painel inferior de notícias (`BN` / `BFW`) + `Bloomberg Intelligence (BIP)`.
3. **`F3: GP <GO>` — Candlesticks OHLC + Bollinger Bands + RSI(14) + Curva de Juros**
   - Candlesticks OHLC reais com pavio, `SMA 20`, `SMA 50`, `Bollinger Bands (20,2)` sombreadas, sub-gráfico `RSI(14)`, barras de `Volume`, *Crosshair* com tooltip OHLCV e Curva de Juros US Swaps ao vivo.
4. **`F4: ALLQ <GO>` — Level 2 Market Maker Order Book & Time/Sales (`QR`)**
   - Livro de ofertas nível 2 por Market Maker (`NSDQ`, `ARCA`, `BATS`, `EDGX`, `NYSE`, `IEXG`) e fita de negócios em tempo real.
5. **`F5: WEI <GO>` — World Equity Indices Monitor**
   - Monitor global de bolsas (Américas, Europa/EMEA e Ásia-Pacífico).
6. **`F6: TOP <GO>` — Bloomberg Live News & Intelligence Desk**
   - Central de notícias em tempo real com leitor completo de artigos.
7. **`F7: OMON <GO>` — Options Monitor & Calculadora Black-Scholes em Tempo Real**
   - Grade de Calls e Puts com preço teórico Black-Scholes e Gregas (`Delta`, `Gamma`, `Vega`, `Theta`, `IV %`) recalculadas ao vivo + gráfico de **Implied Volatility Smile (`OVDV`)**.
8. **`F8: PORT / EMSX <GO>` — Portfolio Risk Analytics & Boleta de Execução de Ordens**
   - Cálculo de `NAV`, `Unrealized/Intraday/Realized P&L`, `1D VaR (95%)`, `Sharpe Ratio` e boleta `EMSX` funcional para comprar/vender ativos (`MKT` ou `LMT`) com atualização instantânea da carteira e do `Execution Blotter`.
9. **`F9: IMAP / FXC <GO>` — S&P 500 Sector Heatmap & Matriz Cambial 8x8**
   - Mapa de calor interativo por setores do S&P 500 + matriz cruzada ao vivo de 8 moedas (`USD`, `EUR`, `JPY`, `GBP`, `CHF`, `CAD`, `AUD`, `BRL`).
10. **`F10: QUAD <GO>` — 4-Panel (2x2) Institutional Launchpad + `IB Chat`**
    - Exibe simultaneamente 4 telas (`USSW`, `FA`, `GP` e `ALLQ`) em grade 2x2 + janela de chat **Instant Bloomberg (`IB`)** com alertas automáticos de ordens e blocos.

---

## Como Executar, Compilar e Testar

### 1. Executar no Windows
```powershell
.\build\bloomberg_terminal.exe
```

### 2. Recompilar e Rodar a Suíte de Testes (`CTest`) no Windows
```powershell
$env:PATH = "C:\msys64\ucrt64\bin;C:\msys64\usr\bin;" + $env:PATH
cmake -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 8
ctest --test-dir build --output-on-failure -V
```

### 3. Compilar e Testar no Linux (Ubuntu / Debian)
```bash
sudo apt update && sudo apt install -y build-essential cmake git libgl1-mesa-dev xorg-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure -V
./build/bloomberg_terminal
```
