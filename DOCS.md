# Documentação de Arquitetura e Bibliotecas (`DOCS.md`)

Este documento detalha todas as bibliotecas externas, APIs nativas do sistema operacional, módulos da biblioteca padrão **C++20 (STL)** e decisões de engenharia utilizadas no **Bloomberg Professional Terminal Clone v3.0**.

---

## 1. Bibliotecas de Terceiros (Gerenciadas via CMake `FetchContent`)

Todas as bibliotecas gráficas são baixadas e compiladas automaticamente pelo [CMakeLists.txt](file:///e:/Imagens/CodeSignal/CV/Google%20Antigravity/TerminalCopy/CMakeLists.txt) sem exigir instalação manual prévia:

| Biblioteca | Versão / Tag | Licença | Papel no Projeto |
| :--- | :--- | :--- | :--- |
| **[Dear ImGui](https://github.com/ocornut/imgui)** | `v1.91.5-docking` | MIT | Motor de interface gráfica Immediate-Mode acelerado por GPU. Responsável pelas tabelas de alta densidade (`ImGuiTable`), barras de comando, menus suspensos (`96) Actions`, `97) Output`, `98) Settings`), modais de notícias e suporte a *Multi-Window Docking*. |
| **[ImPlot](https://github.com/epezent/implot)** | `v0.16` | MIT | Biblioteca de plotagem científica e financeira de alta performance sobre o ImGui. Utilizada na tela `GP <GO>` (Candlesticks OHLC customizados via `ImPlot::BeginItem`, Bandas de Bollinger sombreadas `PlotShaded`, médias móveis `SMA 20/50`, sub-gráfico `RSI 14`, barras de volume), na curva de juros ao vivo (`GC / USSW`), nos *Sparklines* da tela `FA` e na curva de *Volatility Smile* (`OMON`). |
| **[GLFW](https://github.com/glfw/glfw)** | `3.4` | zlib/libpng | Camada multiplataforma (**Windows Win32** e **Linux X11/Wayland**) para criação da janela nativa, gerenciamento do contexto OpenGL 3.3 Core Profile, captura de teclado (`F1`–`F10`, `Ctrl+L`, `ESC`), mouse e loop adaptativo de economia de energia (`glfwWaitEventsTimeout`). |

---

## 2. Bibliotecas do Sistema e Gráficos Nativos

| Biblioteca / API | Plataforma | Papel no Projeto |
| :--- | :--- | :--- |
| **OpenGL 3.3 Core (`opengl32` / `libGL`)** | Windows & Linux | Renderização acelerada por hardware em 60 FPS de todos os vértices, linhas de grade de 1px, textos monoespaçados e gráficos. |
| **WinHTTP (`winhttp.lib`)** | Windows | Cliente HTTPS nativo do Windows utilizado na thread de background ([src/market_data.cpp](file:///e:/Imagens/CodeSignal/CV/Google%20Antigravity/TerminalCopy/src/market_data.cpp)) para buscar cotações reais em tempo real na API REST pública da Binance (`/api/v3/ticker/price?symbol=BTCUSDT`) sem bloquear a UI. |
| **GDI32 & DWMAPI (`gdi32`, `dwmapi`)** | Windows | Integração de janela e composição de área de trabalho exigida pelo backend Win32 do GLFW. |
| **POSIX Threads / WinThreads (`Threads::Threads`)** | Windows & Linux | Suporte de sistema para multithreading (`std::jthread`, `std::mutex`, `std::atomic`). |

---

## 3. Recursos da Biblioteca Padrão C++20 (ISO C++20 STL)

O projeto foi construído estritamente sob o padrão **ISO C++20** (`CMAKE_CXX_STANDARD 20`) e validado contra as **[ISO C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines)**:

- **`<thread>` & `<stop_token>` (`std::jthread`)**: Gerenciamento RAII da thread produtora de ticks de mercado e requisições HTTPS com parada cooperativa automática na destruição (`CP.26`).
- **`<atomic>` (`std::atomic`, `std::memory_order`)**: Implementação da fila circular Lock-Free *Single-Producer Single-Consumer* (`SPSCRingBuffer<TickEvent, 1024>`) em [src/market_data.h](file:///e:/Imagens/CodeSignal/CV/Google%20Antigravity/TerminalCopy/src/market_data.h), com alinhamento de linha de cache `alignas(64)` (`CP.100` / `Per.19`) para evitar *false sharing*.
- **`<span>` & `<string_view>` (`std::span`, `std::string_view`)**: Passagem de séries temporais e comandos sem cópias ou alocações desnecessárias na memória heap (`F.16`, `SL.str.2`).
- **`<numbers>` & `<cmath>` (`std::numbers::sqrt2`, `std::erfc`)**: Cálculo analítico exato da distribuição normal acumulada ($\Phi(x)$), precificação de opções europeias via **Black-Scholes-Merton** e cálculo das Gregas ($\Delta, \Gamma, \nu, \Theta$) em [src/quant_math.h](file:///e:/Imagens/CodeSignal/CV/Google%20Antigravity/TerminalCopy/src/quant_math.h).
- **`<filesystem>` & `<fstream>`**: Exportação real de relatórios financeiros da tela `FA` para arquivos `.csv` (compatível com Excel/XLTP) e `.html` (estilizado para impressão/PDF) no diretório `exports/`.

---

## 4. Arquitetura de Software e Design Patterns (Padrões de Projeto)

O projeto adota a arquitetura padrão da indústria para terminais financeiros e motores gráficos em C++ de baixa latência:

### 4.1 Padrões Arquiteturais
1. **Model-View-Presenter (MVP) Desacoplado sobre Immediate-Mode GUI (IMGUI)**:
   - **Model & Domain Engine (`src/quant_math.h`, `src/market_data.h`, `src/market_data.cpp`)**: Camada 100% independente de interface gráfica. Não inclui cabeçalhos do OpenGL, GLFW ou ImGui — o que permite que o executável de testes (`bloomberg_tests`) compile e valide toda a matemática quantitativa, concorrência e contabilidade de ordens de forma isolada e ultrarrápida.
   - **View / Presenter (`src/terminal_app.h`, `src/terminal_app.cpp`, `src/theme.h`)**: Consome o estado do `MarketSimulator` e projeta as 10 telas institucionais (`USSW`, `FA`, `GP`, `ALLQ`, `WEI`, `TOP`, `OMON`, `PORT/EMSX`, `IMAP/FXC`, `QUAD`) a 60 FPS.
   - **Platform Host (`src/main.cpp`)**: Gerencia o ciclo de vida da janela nativa do sistema operacional, contexto OpenGL 3.3 Core e carregamento de fontes.
2. **Event-Driven Producer-Consumer Pipeline (Arquitetura de Baixa Latência)**:
   - Separação estrita entre a **Thread Produtora de Dados (`std::jthread`)** (que executa simulação estocástica e chamadas de rede HTTPS `WinHTTP`) e a **Thread de Renderização OpenGL**, comunicando-se exclusivamente via fila circular **Lock-Free SPSC**.
3. **Data-Oriented Design (DOD) & Localidade de Cache**:
   - Séries históricas (`std::vector<double>` para OHLCV, SMA, Bollinger, RSI) e linhas de tabelas financeiras são armazenadas em blocos contíguos de memória (zero *pointer chasing*), maximizando a eficiência das caches L1/L2 da CPU durante o desenho dos gráficos e grades.

### 4.2 Design Patterns (GoF & Concorrência C++)

| Design Pattern | Categoria | Implementação no Código |
| :--- | :--- | :--- |
| **Lock-Free Producer-Consumer Queue** | Concorrência | `SPSCRingBuffer<TickEvent, 1024>` ([src/market_data.h](file:///e:/Imagens/CodeSignal/CV/Google%20Antigravity/TerminalCopy/src/market_data.h)) transfere eventos da thread de mercado para a UI em $O(1)$ sem `mutex`, usando `std::atomic` com `memory_order_acquire/release` e `alignas(64)`. |
| **Command Pattern** | Comportamental (GoF) | `TerminalApp::ExecuteCommand(std::string_view)` ([src/terminal_app.cpp](file:///e:/Imagens/CodeSignal/CV/Google%20Antigravity/TerminalCopy/src/terminal_app.cpp)) interpreta comandos textuais da barra Bloomberg (`"AAPL US Equity OMON"`, `"USSW"`, `"PORT"`), altera o ativo de contexto e despacha a ação, integrando-se ao motor de **Autocomplete**. |
| **State Pattern** | Comportamental (GoF) | `enum class ScreenMode` ([src/terminal_app.h](file:///e:/Imagens/CodeSignal/CV/Google%20Antigravity/TerminalCopy/src/terminal_app.h)) controla a máquina de estados das 10 telas principais do terminal (`F1` a `F10`). |
| **Composite Pattern (UI Views)** | Estrutural (GoF) | Cada módulo visual (`RenderUSSWTopMatrix`, `RenderFAMainTable`, `RenderScreenGP`, `RenderScreenALLQ`) é um componente autônomo componível. A tela **`F10: QUAD LAUNCHPAD`** reutiliza esses 4 componentes diretamente dentro de uma grade 2x2 sem duplicar código. |
| **Observer / Event Wire** | Comportamental (GoF) | A execução de uma ordem na boleta `EMSX` (`SubmitEMSXOrder`) propaga atualizações automáticas para a carteira (`PORT`), para o `Execution Blotter` e dispara alertas em tempo real no **Instant Bloomberg (`IB Chat`)**. |
| **Flyweight / Value Caching** | Estrutural / Performance | `RatePair::RefreshCache` pré-formata strings numéricas (`cached_val`, `cached_chg`) apenas quando um tick altera a cotação, evitando formatação repetitiva (`snprintf`) a cada frame de renderização. |
| **RAII (Resource Acquisition Is Initialization)** | Idioma C++ / Core Guidelines | Gerenciamento determinístico de memória, arquivos (`std::ofstream`), threads (`std::jthread`) e sincronização (`std::lock_guard<std::mutex>`) com zero uso de `new`/`delete`. |

---

## 5. Estrutura de Arquivos do Projeto

```text
TerminalCopy/
├── CMakeLists.txt          # Configuração CMake C++20, FetchContent (GLFW, ImGui, ImPlot) e CTest
├── README.md               # Guia rápido de uso, telas (F1-F10) e compilação Windows/Linux
├── DOCS.md                 # Documentação detalhada das bibliotecas e arquitetura C++20
├── src/
│   ├── main.cpp            # Ponto de entrada, contexto GLFW/OpenGL3, fontes e loop adaptativo
│   ├── theme.h             # Paleta de cores constexpr oficial do Bloomberg Terminal
│   ├── theme.cpp           # Configuração de estilo ImGui (bordas 1px, 0px rounding, alta densidade)
│   ├── quant_math.h        # Motor quantitativo puro C++20 (Black-Scholes, Gregas, SMA, Bollinger, RSI)
│   ├── market_data.h       # Fila Lock-Free SPSC e modelos de dados (USSW, FA, ALLQ, OMON, PORT, FXC)
│   ├── market_data.cpp     # Simulador em tempo real (std::jthread) + cliente HTTPS WinHTTP
│   ├── terminal_app.h      # Declaração da classe principal da aplicação e estados das 10 telas
│   └── terminal_app.cpp    # Renderização das 10 telas (F1-F10), Autocomplete, IB Chat e Exportador
└── tests/
    └── unit_tests.cpp      # Suíte de 51 testes unitários e de concorrência (CTest)
```
