#include "market_data.h"
#include "quant_math.h"
#include <random>
#include <cmath>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <chrono>
#include <ctime>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#endif

void RatePair::RefreshCache(int val_dec, int chg_dec) {
    if (has_value) {
        std::snprintf(cached_val, sizeof(cached_val), "%.*f", val_dec, value);
    } else {
        cached_val[0] = '\0';
    }
    if (has_change) {
        std::snprintf(cached_chg, sizeof(cached_chg), "%+.*f", chg_dec, change);
    } else {
        cached_chg[0] = '\0';
    }
}

MarketSimulator::MarketSimulator() {
    InitUSSWData();
    InitEquitiesData();
    InitNewsData();
    InitPortfolioAndFXData();
    RefreshAllCaches();

    // CP.26 / RAII: std::jthread automatically requests stop and joins on destruction
    worker_thread_ = std::jthread([this](std::stop_token stoken) {
        WorkerLoop(stoken);
    });
}

void MarketSimulator::RefreshAllCaches() noexcept {
    for (auto& r : ussw_rows_) {
        r.gv_ask_chg.RefreshCache(3, 3);
        r.swp_govt.RefreshCache(2, 2);
        r.swap_mid.RefreshCache(3, 3);
        r.fn_gv.RefreshCache(1, 1);
        r.fn_sw.RefreshCache(1, 1);
        r.fh_gv.RefreshCache(1, 1);
        r.fh_sw.RefreshCache(1, 1);
    }
}

std::string MarketSimulator::GetFeedStatus() const {
    std::lock_guard<std::mutex> lk(status_mutex_);
    return last_web_feed_status_;
}

void MarketSimulator::RecomputeBlackScholesChain(EquityProfile& eq, double days_to_expiry, double r) {
    double S = std::max(1.0, eq.last_price);
    double T = std::max(1.0, days_to_expiry) / 365.0;
    double step = (S > 1000.0) ? 500.0 : (S > 100.0 ? 2.5 : 1.0);
    double center_strike = std::round(S / step) * step;

    eq.option_chain.clear();
    for (int i = -6; i <= 6; ++i) {
        OptionChainRow row;
        row.strike = center_strike + i * step;
        double K = std::max(0.5, row.strike);

        // Volatility smile curve (higher IV for OTM strikes)
        double moneyness = (K - S) / S;
        double base_iv = (eq.ticker == "BTC") ? 0.52 : (eq.ticker == "NVDA" ? 0.42 : 0.22);
        double sigma = base_iv + 1.45 * (moneyness * moneyness) - 0.12 * moneyness;
        sigma = std::clamp(sigma, 0.10, 1.50);
        row.iv_pct = sigma * 100.0;

        const auto bs = QuantMath::PriceEuropeanOption(S, K, T, sigma, r);

        double spread = std::max(0.02, bs.call_price * 0.015);
        row.call_bid = std::max(0.01, bs.call_price - spread * 0.5);
        row.call_ask = bs.call_price + spread * 0.5;
        row.put_bid  = std::max(0.01, bs.put_price - spread * 0.5);
        row.put_ask  = bs.put_price + spread * 0.5;

        row.call_delta = bs.call_delta;
        row.put_delta  = bs.put_delta;
        row.call_gamma = bs.gamma;
        row.put_gamma  = bs.gamma;
        row.call_vega  = bs.vega;
        row.put_vega   = bs.vega;
        row.call_theta = bs.call_theta;
        row.put_theta  = bs.put_theta;

        eq.option_chain.push_back(row);
    }
}

void MarketSimulator::InitUSSWData() {
    ussw_rows_ = {
        {"2Y",  {1.600, +0.000, true, true}, { 4.25, +0.30, true, true}, {1.639, -0.001, true, true}, 1.689, true,  { 0.0,  0.0, false, false}, {-4.5, -0.2, true, true}, 1.674, true,  {  8.2, -0.8, true, true}, {-3.9, +0.0, true, true}},
        {"3Y",  {1.576, +0.000, true, true}, { 1.25, +0.06, true, true}, {1.592, +0.002, true, true}, 1.657, true,  { 8.8, -0.2, true,  true},  {-1.0, +0.1, true, true}, 1.613, true,  {  5.3, +0.0, true, true}, { 0.6, +0.1, true, true}},
        {"4Y",  {1.585, +0.000, true, true}, {-0.62, +0.07, true, true}, {1.571, -0.004, true, true}, 0.000, false, { 0.0,  0.0, false, false}, { 0.0,  0.0, false,false},0.000, false, {  0.0, +0.0, true, true}, { 0.0, +0.0, true, true}},
        {"5Y",  {1.576, +0.000, true, true}, {-0.75, -0.15, true, true}, {1.572, +0.001, true, true}, 1.601, true,  { 3.6, -0.1, true,  true},  { 2.8, +0.0, true, true}, 1.599, true,  {  3.6, +0.1, true, true}, { 4.0, +0.0, true, true}},
        {"7Y",  {1.663, +0.000, true, true}, {-6.06, +0.20, true, true}, {1.602, +0.001, true, true}, 1.612, true,  {-4.5, -0.1, true,  true},  { 5.0, +0.0, true, true}, 0.000, false, {  0.0, +0.0, true, true}, { 0.0, +0.0, true, true}},
        {"10Y", {1.752, +0.000, true, true}, {-7.50, -0.06, true, true}, {1.678, -0.001, true, true}, 1.738, true,  {-1.0, -0.7, true,  true},  {14.1, -0.1, true, true}, 1.945, true,  { 19.5, +0.6, true, true}, {27.3, +0.0, true, true}},
        {"30Y", {1.885, +0.000, true, true}, {-37.38,+0.13, true, true}, {1.861,  0.000, true, false},2.326, true,  { 0.0, +0.0, true,  true},  {54.3, +0.0, true, true}, 2.052, true,  {-16.8, +0.4, true, true}, {33.5, -0.1, true, true}}
    };
    ussw_rows_[6].gv_ask_chg.value = 2.234;

    indices_ = {
        {"Dow Jones",                "DJIA",    "Americas", 27025.88, +23.90, +0.09, +15.8},
        {"S&P 500 Index",            "S&P 500", "Americas",  2997.95,  +8.26, +0.28, +19.6},
        {"NASDAQ Composite Index",   "CCMP",    "Americas",  8156.85, +32.67, +0.40, +22.9},
        {"Bloomberg European 500",   "BE500",   "EMEA",       262.19,  -0.36, -0.14, +12.4}
    };

    world_indices_ = {
        {"Dow Jones Industrial",     "INDU",    "Americas", 27025.88, +23.90, +0.09, +15.8},
        {"S&P 500 Index",            "SPX",     "Americas",  2997.95,  +8.26, +0.28, +19.6},
        {"NASDAQ Composite",         "CCMP",    "Americas",  8156.85, +32.67, +0.40, +22.9},
        {"Russell 2000 Index",       "RTY",     "Americas",  1562.40,  +6.15, +0.39, +14.2},
        {"S&P/TSX Composite",        "SPTSX",   "Americas", 16682.10, +41.20, +0.25, +16.4},
        {"Ibovespa Brasil Sao Paulo","IBOV",    "Americas", 104815.0, +680.0, +0.65, +19.2},
        {"Bloomberg European 500",   "BE500",   "EMEA",       262.19,  -0.36, -0.14, +12.4},
        {"Euro Stoxx 50 Pr",         "SX5E",    "EMEA",      3548.80,  -4.12, -0.12, +18.2},
        {"FTSE 100 Index",           "UKX",     "EMEA",      7344.92, +11.45, +0.16,  +9.1},
        {"DAX Index",                "DAX",     "EMEA",     12468.50, +22.30, +0.18, +18.0},
        {"CAC 40 Index",             "CAC",     "EMEA",      5659.10,  -8.40, -0.15, +19.6},
        {"Nikkei 225",               "NKY",     "APAC",     22098.84, +78.50, +0.36, +10.4},
        {"Hang Seng Index",          "HSI",     "APAC",     26092.20,-112.40, -0.43,  +1.0},
        {"CSI 300 Index",            "SHSZ300", "APAC",      3891.20, +14.80, +0.38, +29.2},
        {"S&P/ASX 200",              "AS51",    "APAC",      6724.60, +19.10, +0.28, +19.1}
    };

    cash_rates_ = {
        {"1M LIBOR",  1.87750},
        {"3M LIBOR",  2.00325},
        {"6M LIBOR",  1.98588},
        {"1Y LIBOR",  1.99225},
        {"Fed Funds", 1.85000},
        {"O/N Repo",  1.97000},
        {"SOFR",      2.05000}
    };

    futures_ = {
        {"5 Year",     "118-30+", "+0-00\xC2\xBC", true},
        {"10 Year",    "129-29",  "+0-00",         true},
        {"LONG BOND",  "160-09",  "+0-03",         true},
        {"ULTRA BOND", "187-25",  "+0-08",         true},
        {"5Y Swap",    "99-23\xC2\xBC", "-0-02",   false},
        {"10Y Swap",   "98-10",   "-0-02+",        false},
        {"30Y Swap",   "135-25",  "+0-00",         true}
    };

    swaptions_ = {
        {"1Y",  {46.280, 47.880, 46.860, 44.670, 41.610, 35.619}},
        {"2Y",  {47.910, 46.500, 44.630, 42.490, 39.590, 47.140}},
        {"3Y",  {48.120, 45.030, 42.330, 40.870, 38.370, 48.560}},
        {"4Y",  {45.510, 43.210, 40.300, 38.570, 36.940, 50.650}},
        {"5Y",  {42.650, 40.260, 38.355, 36.700, 35.500, 48.210}},
        {"7Y",  {39.660, 37.640, 35.340, 34.730, 33.990, 46.630}},
        {"10Y", {37.290, 34.450, 33.160, 32.810, 32.170, 44.840}}
    };
}

static void PopulateAnalyticsAndBook(MarketSimulator* sim, EquityProfile& eq, double base_price) {
    std::mt19937 rng(1337 + static_cast<unsigned int>(eq.ticker[0]));
    std::normal_distribution<double> dist(0.0, base_price * 0.011);
    std::uniform_real_distribution<double> vol_dist(1.8e6, 5.5e6);

    double p = base_price * 0.88;
    for (int i = 0; i < 90; ++i) {
        double o = p;
        double c = o + dist(rng);
        double h = std::max(o, c) + std::abs(dist(rng)) * 0.75;
        double l = std::min(o, c) - std::abs(dist(rng)) * 0.75;
        eq.ohlc_open.push_back(o);
        eq.ohlc_high.push_back(h);
        eq.ohlc_low.push_back(l);
        eq.ohlc_close.push_back(c);
        eq.ohlc_volume.push_back(vol_dist(rng));
        eq.price_history.push_back(c);
        p = c;
    }
    eq.ohlc_close.back() = eq.last_price;
    eq.price_history.back() = eq.last_price;

    // Compute SMA 20, SMA 50, Bollinger Bands (20, 2) & RSI (14) via QuantMath
    auto techs = QuantMath::ComputeTechnicals(eq.price_history);
    eq.sma20    = std::move(techs.sma20);
    eq.sma50    = std::move(techs.sma50);
    eq.bb_upper = std::move(techs.bb_upper);
    eq.bb_lower = std::move(techs.bb_lower);
    eq.rsi14    = std::move(techs.rsi14);

    const char* mmids[] = { "NSDQ", "ARCA", "BATS", "EDGX", "NYSE", "IEXG", "MEMX", "BYXX" };
    eq.order_book.clear();
    for (int i = 0; i < 8; ++i) {
        double step = i * 0.01;
        eq.order_book.push_back({
            mmids[i],
            eq.bid - step,
            (i + 1) * 100 + (i * 37) % 400,
            eq.ask + step,
            (i + 1) * 100 + (i * 53) % 300
        });
    }

    eq.trades = {
        {"15:44:12", eq.last_price,        300, "NSDQ", true},
        {"15:44:10", eq.last_price - 0.01, 100, "ARCA", false},
        {"15:44:08", eq.last_price,        500, "NYSE", true},
        {"15:44:05", eq.last_price + 0.01, 200, "BATS", true},
        {"15:44:01", eq.last_price - 0.01, 450, "EDGX", false},
        {"15:43:58", eq.last_price,        120, "IEXG", true}
    };

    sim->RecomputeBlackScholesChain(eq, 30.0, 0.0185);
}

void MarketSimulator::InitEquitiesData() {
    EquityProfile mcd;
    mcd.ticker = "MCD";
    mcd.exchange = "US";
    mcd.yellow_key = "Equity";
    mcd.full_name = "MCDONALDS CORP Equity";
    mcd.short_name = "McDonald's Corp";
    mcd.last_price = 113.56;
    mcd.change = -1.08;
    mcd.bid = 113.55;
    mcd.ask = 113.56;
    mcd.bid_ask_size = "3x1";
    mcd.last_time = "15:29 d";
    mcd.volume = 3279449;
    mcd.open_price = 114.99;
    mcd.high_price = 115.51;
    mcd.low_price = 113.42;
    mcd.val_traded = "374.721M";

    mcd.fa_rows = {
        {"Market Capitalization", false, true,  false, {102477.1, 88448.2,  96098.5,  90223.7, 107129.4,  96843.8,     0.0}, {true, true, true, true, true, true, false}},
        {"- Cash & Equivalents",  false, false, false, {  2335.7,  2336.1,   2798.7,   2077.9,   7685.5,   3128.0,     0.0}, {true, true, true, true, true, true, false}},
        {"+ Preferred & Other",   false, false, false, {     0.0,     0.0,      0.0,      0.0,      0.0,      0.0,     0.0}, {true, true, true, true, true, true, false}},
        {"+ Total Debt",          false, false, false, { 12500.4, 13632.5,  14129.8,  14935.7,  24122.1,  26010.0,     0.0}, {true, true, true, true, true, true, false}},
        {"Enterprise Value",      false, true,  false, {112641.8, 99744.6, 107429.6, 103081.5, 123566.0, 119725.8,     0.0}, {true, true, true, true, true, true, false}},
        {"Revenue, Adj",          false, true,  true,  { 27006.0, 27567.0,  28105.7,  27441.3,  25413.0,  25125.3, 24439.1}, {true, true, true, true, true, true, true}},
        {"Growth %, YoY",         true,  false, false, {    12.2,     2.1,      2.0,     -2.4,     -7.4,     -3.4,    -3.8}, {true, true, true, true, true, true, true}},
        {"Gross Profit, Adj",     false, true,  false, { 10686.6, 10816.3,  10902.7,  10455.7,   9789.2,   9997.3, 10060.1}, {true, true, true, true, true, true, true}},
        {"Margin %",              true,  false, false, {    39.6,    39.2,     38.8,     38.1,     38.5,     39.8,    41.2}, {true, true, true, true, true, true, true}},
        {"EBITDA, Adj",           false, true,  false, {  9940.8, 10101.1,  10349.4,   9593.7,   8936.3,   9398.4,  9333.7}, {true, true, true, true, true, true, true}},
        {"Margin %",              true,  false, false, {    36.8,    36.6,     36.8,     35.0,     35.2,     37.4,    38.2}, {true, true, true, true, true, true, true}},
        {"Net Income, Adj",       false, true,  false, {  5500.6,  5470.0,   5585.9,   4757.8,   4682.1,   4930.0,  4679.5}, {true, true, true, true, true, true, true}},
        {"Margin %",              true,  false, false, {    20.4,    19.8,     19.9,     17.3,     18.4,     19.6,    19.1}, {true, true, true, true, true, true, true}},
        {"EPS, Adj",              false, true,  false, {    5.27,    5.37,     5.55,     4.82,     4.96,     5.44,    5.55}, {true, true, true, true, true, true, true}},
        {"Growth %, YoY",         true,  false, false, {    14.1,     1.9,      3.4,    -13.2,      2.9,     16.0,    11.8}, {true, true, true, true, true, true, true}},
        {"Cash from Operations",  false, true,  true,  {  7150.1,  6966.1,   7120.7,   6730.3,   6539.1,   6293.6,     0.0}, {true, true, true, true, true, true, false}},
        {"Capital Expenditures",  false, true,  false, { -2729.8, -3049.2,  -2824.7,  -2583.4,  -1813.9,  -1749.7, -1984.8}, {true, true, true, true, true, true, true}},
        {"Free Cash Flow",        false, true,  false, {  4420.3,  3916.9,   4296.0,   4146.9,   4725.2,   4543.9,  4475.3}, {true, true, true, true, true, true, true}}
    };
    PopulateAnalyticsAndBook(this, mcd, mcd.last_price);

    EquityProfile aapl = mcd;
    aapl.ticker = "AAPL";
    aapl.exchange = "US";
    aapl.yellow_key = "Equity";
    aapl.full_name = "APPLE INC Equity";
    aapl.short_name = "Apple Inc";
    aapl.last_price = 228.45;
    aapl.change = +3.15;
    aapl.bid = 228.44;
    aapl.ask = 228.46;
    aapl.bid_ask_size = "12x8";
    aapl.last_time = "15:59 d";
    aapl.volume = 48192300;
    aapl.open_price = 225.80;
    aapl.high_price = 229.10;
    aapl.low_price = 225.10;
    aapl.val_traded = "10.982B";
    aapl.fa_rows = {
        {"Market Capitalization", false, true,  false, {2450120.0, 2680400.0, 2890100.0, 3120500.0, 3420800.0, 3480900.0,      0.0}, {true, true, true, true, true, true, false}},
        {"- Cash & Equivalents",  false, false, false, {  62639.0,   48304.0,   61555.0,   65171.0,   67150.0,   68200.0,      0.0}, {true, true, true, true, true, true, false}},
        {"+ Preferred & Other",   false, false, false, {      0.0,       0.0,       0.0,       0.0,       0.0,       0.0,      0.0}, {true, true, true, true, true, true, false}},
        {"+ Total Debt",          false, false, false, { 124719.0,  120069.0,  111088.0,  106629.0,  101304.0,   99800.0,      0.0}, {true, true, true, true, true, true, false}},
        {"Enterprise Value",      false, true,  false, {2512200.0, 2752165.0, 2939633.0, 3161958.0, 3454954.0, 3512500.0,      0.0}, {true, true, true, true, true, true, false}},
        {"Revenue, Adj",          false, true,  true,  { 365817.0,  394328.0,  383285.0,  391035.0,  412500.0,  418200.0, 438900.0}, {true, true, true, true, true, true, true}},
        {"Growth %, YoY",         true,  false, false, {     33.3,       7.8,      -2.8,       2.0,       5.5,       6.1,      6.4}, {true, true, true, true, true, true, true}},
        {"Gross Profit, Adj",     false, true,  false, { 152836.0,  170782.0,  169148.0,  180683.0,  192400.0,  195800.0, 206200.0}, {true, true, true, true, true, true, true}},
        {"Margin %",              true,  false, false, {     41.8,      43.3,      44.1,      46.2,      46.6,      46.8,     47.0}, {true, true, true, true, true, true, true}},
        {"EBITDA, Adj",           false, true,  false, { 120233.0,  130541.0,  125820.0,  134661.0,  143800.0,  146200.0, 154500.0}, {true, true, true, true, true, true, true}},
        {"Margin %",              true,  false, false, {     32.9,      33.1,      32.8,      34.4,      34.9,      35.0,     35.2}, {true, true, true, true, true, true, true}},
        {"Net Income, Adj",       false, true,  false, {  94680.0,   99803.0,   96995.0,  101956.0,  109400.0,  111800.0, 118500.0}, {true, true, true, true, true, true, true}},
        {"Margin %",              true,  false, false, {     25.9,      25.3,      25.3,      26.1,      26.5,      26.7,     27.0}, {true, true, true, true, true, true, true}},
        {"EPS, Adj",              false, true,  false, {     5.61,      6.11,      6.13,      6.57,      7.15,      7.32,     7.85}, {true, true, true, true, true, true, true}},
        {"Growth %, YoY",         true,  false, false, {     71.0,       8.9,       0.3,       7.2,       8.8,       9.4,      9.8}, {true, true, true, true, true, true, true}},
        {"Cash from Operations",  false, true,  true,  { 104038.0,  122151.0,  110543.0,  118254.0,  126400.0,  128900.0,      0.0}, {true, true, true, true, true, true, false}},
        {"Capital Expenditures",  false, true,  false, { -11085.0,  -10708.0,  -10959.0,   -9447.0,  -10200.0,  -10500.0, -11200.0}, {true, true, true, true, true, true, true}},
        {"Free Cash Flow",        false, true,  false, {  92953.0,  111443.0,   99584.0,  108807.0,  116200.0,  118400.0, 124800.0}, {true, true, true, true, true, true, true}}
    };
    PopulateAnalyticsAndBook(this, aapl, aapl.last_price);

    EquityProfile nvda = aapl;
    nvda.ticker = "NVDA";
    nvda.exchange = "US";
    nvda.yellow_key = "Equity";
    nvda.full_name = "NVIDIA CORP Equity";
    nvda.short_name = "NVIDIA Corp";
    nvda.last_price = 138.60;
    nvda.change = +4.82;
    nvda.bid = 138.58;
    nvda.ask = 138.61;
    nvda.bid_ask_size = "25x14";
    nvda.volume = 64210900;
    nvda.open_price = 134.20;
    nvda.high_price = 139.45;
    nvda.low_price = 133.80;
    nvda.val_traded = "8.899B";
    PopulateAnalyticsAndBook(this, nvda, nvda.last_price);

    EquityProfile msft = aapl;
    msft.ticker = "MSFT";
    msft.exchange = "US";
    msft.yellow_key = "Equity";
    msft.full_name = "MICROSOFT CORP Equity";
    msft.short_name = "Microsoft Corp";
    msft.last_price = 426.80;
    msft.change = +2.45;
    msft.bid = 426.78;
    msft.ask = 426.82;
    msft.bid_ask_size = "8x5";
    msft.volume = 19840200;
    msft.open_price = 424.10;
    msft.high_price = 428.00;
    msft.low_price = 423.50;
    msft.val_traded = "8.467B";
    PopulateAnalyticsAndBook(this, msft, msft.last_price);

    EquityProfile petr = mcd;
    petr.ticker = "PETR4";
    petr.exchange = "BZ";
    petr.yellow_key = "Equity";
    petr.full_name = "PETROBRAS PN Equity";
    petr.short_name = "Petroleo Brasileiro SA";
    petr.last_price = 37.85;
    petr.change = +0.42;
    petr.bid = 37.84;
    petr.ask = 37.86;
    petr.bid_ask_size = "45x30";
    petr.volume = 34120500;
    petr.open_price = 37.40;
    petr.high_price = 38.10;
    petr.low_price = 37.25;
    petr.val_traded = "1.291B";
    PopulateAnalyticsAndBook(this, petr, petr.last_price);

    EquityProfile btc = aapl;
    btc.ticker = "BTC";
    btc.exchange = "USD";
    btc.yellow_key = "Curncy";
    btc.full_name = "BTCUSD Spot Curncy";
    btc.short_name = "Bitcoin / US Dollar Spot";
    btc.last_price = 89450.00;
    btc.change = +1420.50;
    btc.bid = 89448.00;
    btc.ask = 89452.00;
    btc.bid_ask_size = "4x2";
    btc.volume = 42890;
    btc.open_price = 88029.50;
    btc.high_price = 90120.00;
    btc.low_price = 87850.00;
    btc.val_traded = "3.84B";
    PopulateAnalyticsAndBook(this, btc, btc.last_price);

    equities_ = {mcd, aapl, nvda, msft, petr, btc};
    active_equity_idx_ = 0;
}

void MarketSimulator::InitPortfolioAndFXData() {
    portfolio_ = {
        {"MCD",   "McDonald's Corp",        1500, 108.20, 113.56, -1.08},
        {"AAPL",  "Apple Inc",              2000, 195.40, 228.45, +3.15},
        {"NVDA",  "NVIDIA Corp",            3000, 112.50, 138.60, +4.82},
        {"MSFT",  "Microsoft Corp",          800, 398.00, 426.80, +2.45},
        {"PETR4", "Petroleo Brasileiro PN",10000,  34.10,  37.85, +0.42},
        {"BTC",   "Bitcoin Spot USD",          5,74200.00,89450.00,+1420.50}
    };

    orders_ = {
        {1041, "09:31:04", "BUY",  "AAPL", 500,  "LMT", 225.50, "FILLED"},
        {1042, "10:14:22", "BUY",  "NVDA", 1000, "MKT", 135.80, "FILLED"},
        {1043, "13:05:49", "SELL", "MCD",  200,  "LMT", 114.10, "FILLED"},
        {1044, "14:52:18", "BUY",  "BTC",  2,    "MKT", 88920.0,"FILLED"}
    };

    heatmap_tiles_ = {
        {"AAPL",  "TECHNOLOGY", 3480.0, +1.40, 228.45},
        {"MSFT",  "TECHNOLOGY", 3180.0, +0.58, 426.80},
        {"NVDA",  "TECHNOLOGY", 3390.0, +3.60, 138.60},
        {"GOOGL", "TECHNOLOGY", 2150.0, +1.12, 182.30},
        {"META",  "TECHNOLOGY", 1480.0, -0.45, 589.10},
        {"AVGO",  "TECHNOLOGY",  820.0, +2.15, 178.40},
        {"JPM",   "FINANCIALS",  680.0, +0.85, 238.90},
        {"BAC",   "FINANCIALS",  340.0, -0.32,  44.15},
        {"GS",    "FINANCIALS",  185.0, +1.64, 578.20},
        {"MS",    "FINANCIALS",  195.0, +0.92, 128.40},
        {"V",     "FINANCIALS",  610.0, +0.44, 308.50},
        {"BRK/A", "FINANCIALS",  980.0, +0.25, 698500.0},
        {"MCD",   "CONSUMER",     96.8, -0.94, 113.56},
        {"AMZN",  "CONSUMER",   2210.0, +1.85, 210.40},
        {"TSLA",  "CONSUMER",   1050.0, +4.12, 338.50},
        {"WMT",   "CONSUMER",    680.0, +0.62,  84.90},
        {"COST",  "CONSUMER",    410.0, -0.28, 928.00},
        {"KO",    "CONSUMER",    275.0, -0.55,  63.40},
        {"LLY",   "HEALTHCARE",  790.0, -1.20, 824.50},
        {"UNH",   "HEALTHCARE",  540.0, +0.75, 592.10},
        {"JNJ",   "HEALTHCARE",  375.0, -0.18, 155.80},
        {"XOM",   "ENERGY",      525.0, +1.34, 119.80},
        {"CVX",   "ENERGY",      285.0, +0.88, 158.40},
        {"PETR4", "ENERGY",       98.5, +1.12,  37.85}
    };

    fx_currencies_ = {"USD", "EUR", "JPY", "GBP", "CHF", "CAD", "AUD", "BRL"};
    // Base rates per 1 USD
    double per_usd[8] = {1.0000, 0.9215, 154.62, 0.7885, 0.8842, 1.3980, 1.5340, 5.7650};
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            fx_matrix_[r][c] = per_usd[c] / per_usd[r];
        }
    }

    ib_messages_ = {
        {"15:40:12", "J. ROTH (GS)",   "NY RATES DESK", "Seeing heavy 10Y Swap receiving @ 1.678% ahead of Treasury auction.", false},
        {"15:41:45", "M. SILVA (ITA)", "SP FX DESK",    "USDBRL testing 5.7650 with DI curve pricing +50bps Selic hike.", false},
        {"15:42:30", "BBG ALRT",       "SYSTEM WIRE",   "*BLOCK TRADE ALERT: 25,000 NVDA US Equity @ $138.60 ($3.46M) on ARCA", true},
        {"15:43:55", "A. CHEN (MS)",   "EQ DERIVATIVES","AAPL 30D ATM IV holding 22.0% — strong call skew in 230/235 strikes.", false}
    };
}

void MarketSimulator::SubmitEMSXOrder(std::string_view side, int qty, std::string_view type, double limit_px) {
    if (qty <= 0) return;
    const auto& eq = GetActiveEquity();
    const double fill_px = (type == "LMT" && limit_px > 0.0) ? limit_px : (side == "BUY" ? eq.ask : eq.bid);

    const time_t now = time(nullptr);
    const struct tm* t = localtime(&now);
    char tbuf[32];
    std::snprintf(tbuf, sizeof(tbuf), "%02d:%02d:%02d", t->tm_hour, t->tm_min, t->tm_sec);

    const int next_id = orders_.empty() ? 1001 : (orders_.back().order_id + 1);
    orders_.push_back({next_id, tbuf, std::string(side), eq.ticker, qty, std::string(type), fill_px, "FILLED"});

    const double notional = fill_px * qty;
    if (side == "BUY") cash_balance_usd -= notional;
    else cash_balance_usd += notional;

    bool found = false;
    for (auto& pos : portfolio_) {
        if (pos.ticker == eq.ticker) {
            found = true;
            if (side == "BUY") {
                const double total_cost = pos.avg_cost * pos.quantity + fill_px * qty;
                pos.quantity += qty;
                pos.avg_cost = (pos.quantity > 0) ? (total_cost / pos.quantity) : fill_px;
            } else {
                realized_pnl_usd += (fill_px - pos.avg_cost) * qty;
                pos.quantity -= qty;
            }
            pos.current_price = eq.last_price;
            break;
        }
    }
    if (!found && side == "BUY") {
        portfolio_.push_back({eq.ticker, eq.short_name, qty, fill_px, eq.last_price, eq.change});
    }

    char alert_msg[160];
    std::snprintf(alert_msg, sizeof(alert_msg), "*EMSX EXECUTION: %.*s %d %s @ $%.2f (%.*s) — Order #%d FILLED",
                  static_cast<int>(side.size()), side.data(), qty, eq.ticker.c_str(), fill_px,
                  static_cast<int>(type.size()), type.data(), next_id);
    PostIBMessage("EMSX ROUTER", alert_msg, true);
}

void MarketSimulator::PostIBMessage(std::string_view sender, std::string_view text, bool is_alert) {
    const time_t now = time(nullptr);
    const struct tm* t = localtime(&now);
    char tbuf[32];
    std::snprintf(tbuf, sizeof(tbuf), "%02d:%02d:%02d", t->tm_hour, t->tm_min, t->tm_sec);
    ib_messages_.push_back({tbuf, std::string(sender), is_alert ? "EMSX / ALRT" : "TRADER DESK", std::string(text), is_alert});
}

void MarketSimulator::InitNewsData() {
    news_ = {
        {407, "BN",  "15:44", "TECH",   "Google Aims to Spread Virtual Reality With $79 Headset (Correct)",
         "Alphabet Inc.'s Google unveiled its Daydream View virtual-reality headset priced at $79, seeking to bring mobile VR to mainstream consumers across Android devices."},
        {407, "BN",  "15:44", "TOP",    "*S.C. GOV HALEY PLANS EVACUATION AHEAD OF HURRICANE MATTHEW: AP",
         "South Carolina Governor Nikki Haley announced coastal evacuation plans ahead of Hurricane Matthew as coastal states prepare emergency operations."},
        {406, "BFW", "15:44", "FX",     "INSIDE LATAM: Colombian Peso, BRL Underperform as Reforms Loom",
         "Latin American currency markets saw the Colombian Peso and Brazilian Real lag peers amid fiscal reform debates and shifting US Treasury swap spreads."},
        {405, "BN",  "15:42", "RATES",  "US TREASURY 10Y SWAP SPREAD TIGHTENS AS CORPORATE ISSUANCE PIPELINE BUILDS",
         "Swap dealers reported active receiving across 5Y and 10Y maturities as investment-grade corporate issuers locked in funding rates."},
        {404, "BN",  "15:39", "EQUITY", "MCDONALD'S CORP LTM FREE CASH FLOW REACHES $4.54B ON GLOBAL COMP SALES",
         "McDonald's Corp financial analysis highlights resilient operating cash flow of $6,293.6M LTM and 39.8% adjusted gross margin."},
        {403, "BN",  "15:35", "EQUITY", "APPLE INC SERVICES REVENUE AND GROSS MARGIN EXPAND TO RECORD HIGHS",
         "Apple Inc. hardware and services ecosystem continues to drive free cash flow generation above $110B annually with strong institutional buyback support."},
        {402, "BFW", "15:31", "RATES",  "SOFR AND O/N REPO VOLUME SURGES AS FRONT-END 2Y TREASURY YIELDS STABILIZE",
         "Money market desks note steady overnight repo funding at 1.97000% while 3M LIBOR-SOFR basis trades in a narrow corridor."},
        {401, "BN",  "15:28", "TOP",    "EUROPEAN STOXX & BE500 CONSOLIDATE AHEAD OF CENTRAL BANK MINUTES",
         "European equities traded near 262.19 on the Bloomberg European 500 index as rate expectations recalibrated across core sovereign curves."}
    };
}

void MarketSimulator::SetActiveEquityIndex(int idx) noexcept {
    if (idx >= 0 && idx < static_cast<int>(equities_.size())) {
        active_equity_idx_ = idx;
    }
}

bool MarketSimulator::SelectEquityByTicker(std::string_view cmd) {
    std::string upper(cmd);
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    for (size_t i = 0; i < equities_.size(); ++i) {
        if (upper.find(equities_[i].ticker) != std::string::npos) {
            active_equity_idx_ = static_cast<int>(i);
            return true;
        }
    }
    return false;
}

void MarketSimulator::PollLiveWebQuotes() {
#ifdef _WIN32
    HINTERNET hSession = WinHttpOpen(L"BloombergTerminalCpp/3.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return;
    WinHttpSetTimeouts(hSession, 1500, 1500, 1500, 1500);
    HINTERNET hConnect = WinHttpConnect(hSession, L"api.binance.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", L"/api/v3/ticker/price?symbol=BTCUSDT", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (hRequest) {
            if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, nullptr)) {
                char buf[256] = {0};
                DWORD dwRead = 0;
                if (WinHttpReadData(hRequest, buf, sizeof(buf) - 1, &dwRead) && dwRead > 0) {
                    std::string resp(buf, dwRead);
                    auto pos = resp.find("\"price\":\"");
                    if (pos != std::string::npos) {
                        double live_btc = std::atof(resp.c_str() + pos + 9);
                        if (live_btc > 100.0) {
                            tick_queue_.Push({TickEvent::Type::EQUITY_QUOTE, 5, 0.0, live_btc});
                            std::lock_guard<std::mutex> lk(status_mutex_);
                            char sbuf[64];
                            std::snprintf(sbuf, sizeof(sbuf), "LIVE HTTPS FEED (BTC $%.2f)", live_btc);
                            last_web_feed_status_ = sbuf;
                        }
                    }
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }
    WinHttpCloseHandle(hSession);
#endif
}

void MarketSimulator::WorkerLoop(std::stop_token stoken) {
    std::mt19937 rng(42);
    std::uniform_int_distribution<int> row_dist(0, 6);
    std::uniform_int_distribution<int> idx_dist(0, 3);
    std::uniform_int_distribution<int> eq_dist(0, 5);
    std::uniform_int_distribution<int> fx_dist(1, 7);
    std::uniform_int_distribution<int> dir_dist(0, 1);

    int cycle = 0;
    while (!stoken.stop_requested()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(350));
        if (!live_ticks_enabled.load(std::memory_order_relaxed)) continue;

        int r = row_dist(rng);
        double delta = (dir_dist(rng) == 1 ? 0.001 : -0.001);
        tick_queue_.Push({TickEvent::Type::USSW_RATE, r, delta, 0.0});

        int i = idx_dist(rng);
        double idx_delta = (dir_dist(rng) == 1 ? 0.25 : -0.25);
        tick_queue_.Push({TickEvent::Type::INDEX_PRICE, i, idx_delta, 0.0});

        int e = eq_dist(rng);
        double eq_delta = (dir_dist(rng) == 1 ? 0.01 : -0.01);
        tick_queue_.Push({TickEvent::Type::EQUITY_QUOTE, e, eq_delta, 0.0});

        int fx_i = fx_dist(rng);
        double fx_delta = (dir_dist(rng) == 1 ? 0.0003 : -0.0003);
        tick_queue_.Push({TickEvent::Type::FX_RATE, fx_i, fx_delta, 0.0});

        ++cycle;
        if (cycle % 10 == 1 && live_web_api_enabled.load(std::memory_order_relaxed)) {
            PollLiveWebQuotes();
        }
    }
}

bool MarketSimulator::UpdateUIState(float dt) {
    bool any_visual_change = false;

    for (auto& row : ussw_rows_) {
        auto decay = [&](RatePair& rp) {
            if (rp.flash_timer > 0.0f) {
                rp.flash_timer = std::max(0.0f, rp.flash_timer - dt);
                if (rp.flash_timer == 0.0f) rp.flash_dir = 0;
                any_visual_change = true;
            }
        };
        decay(row.gv_ask_chg);
        decay(row.swp_govt);
        decay(row.swap_mid);
        decay(row.fn_gv);
        decay(row.fn_sw);
        decay(row.fh_gv);
        decay(row.fh_sw);
    }
    for (auto& idx : indices_) {
        if (idx.flash_timer > 0.0f) {
            idx.flash_timer = std::max(0.0f, idx.flash_timer - dt);
            if (idx.flash_timer == 0.0f) idx.flash_dir = 0;
            any_visual_change = true;
        }
    }

    TickEvent ev;
    while (tick_queue_.Pop(ev)) {
        any_visual_change = true;
        total_ticks_processed.fetch_add(1, std::memory_order_relaxed);

        if (ev.type == TickEvent::Type::USSW_RATE && ev.index >= 0 && ev.index < static_cast<int>(ussw_rows_.size())) {
            auto& rp = ussw_rows_[ev.index].swap_mid;
            rp.value += ev.delta;
            rp.change += ev.delta;
            rp.flash_dir = (ev.delta >= 0.0 ? 1 : -1);
            rp.flash_timer = 0.50f;
            rp.RefreshCache(3, 3);
        } else if (ev.type == TickEvent::Type::INDEX_PRICE && ev.index >= 0 && ev.index < static_cast<int>(indices_.size())) {
            auto& idx = indices_[ev.index];
            idx.price += ev.delta;
            idx.change += ev.delta;
            idx.flash_dir = (ev.delta >= 0.0 ? 1 : -1);
            idx.flash_timer = 0.50f;
            if (ev.index < static_cast<int>(world_indices_.size())) {
                world_indices_[ev.index].price = idx.price;
                world_indices_[ev.index].change = idx.change;
            }
        } else if (ev.type == TickEvent::Type::EQUITY_QUOTE && ev.index >= 0 && ev.index < static_cast<int>(equities_.size())) {
            auto& eq = equities_[ev.index];
            double delta = ev.delta;
            if (ev.abs_price > 0.0) {
                delta = ev.abs_price - eq.last_price;
                eq.last_price = ev.abs_price;
            } else {
                eq.last_price += delta;
            }
            eq.change += delta;
            eq.bid = eq.last_price - 0.01;
            eq.ask = eq.last_price + 0.01;
            eq.volume += 100;
            if (!eq.price_history.empty()) {
                eq.price_history.back() = eq.last_price;
                eq.ohlc_close.back() = eq.last_price;
                eq.ohlc_high.back() = std::max(eq.ohlc_high.back(), eq.last_price);
                eq.ohlc_low.back() = std::min(eq.ohlc_low.back(), eq.last_price);
            }
            for (size_t b = 0; b < eq.order_book.size(); ++b) {
                double step = static_cast<double>(b) * 0.01;
                eq.order_book[b].bid_price = eq.bid - step;
                eq.order_book[b].ask_price = eq.ask + step;
            }
            // Sync Portfolio & Heatmap
            for (auto& pos : portfolio_) {
                if (pos.ticker == eq.ticker) {
                    pos.current_price = eq.last_price;
                    pos.day_change = eq.change;
                }
            }
            for (auto& tile : heatmap_tiles_) {
                if (tile.ticker == eq.ticker) {
                    tile.last_price = eq.last_price;
                }
            }
        } else if (ev.type == TickEvent::Type::FX_RATE && ev.index >= 1 && ev.index < 8) {
            fx_matrix_[0][ev.index] *= (1.0 + ev.delta);
            for (int r = 0; r < 8; ++r) {
                for (int c = 0; c < 8; ++c) {
                    fx_matrix_[r][c] = fx_matrix_[0][c] / fx_matrix_[0][r];
                }
            }
        }
    }

    return any_visual_change;
}
