#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ft::domain {

enum class AssetClass {
    EquityUS,
    EquityKR,
    Crypto,
    Index
};

enum class MarketSession {
    Regular,
    Pre,
    After,
    Overnight
};

struct Candle {
    std::int64_t timestampSec = 0; // Unix epoch seconds (UTC)
    double open = 0.0;
    double high = 0.0;
    double low = 0.0;
    double close = 0.0;
    double volume = 0.0;
    MarketSession session = MarketSession::Regular;
};

struct PriceSeries {
    std::string symbol;
    std::string displayName;
    std::string currency = "USD";
    AssetClass assetClass = AssetClass::EquityUS;
    bool isIntraday = false;
    double regularMarketPrice = 0.0;
    double regularPreviousClose = 0.0;
    double extendedPrice = 0.0;
    MarketSession activeSession = MarketSession::Regular;
    std::vector<Candle> candles;
};

struct SymbolSearchResult {
    std::string symbol;
    std::string name;
    std::string exchange;
    std::string type;
};

struct Quote {
    std::string symbol;
    std::string name;
    std::string region;   // US, KR, EU, ASIA, CRYPTO, FX, RATES
    double price = 0.0;
    double change = 0.0;
    double changePct = 0.0;
    std::string currency = "USD";
    std::vector<double> sparkline;
};

struct SecurityDescription {
    std::string symbol;
    std::string name;
    std::string exchange;
    std::string sector;
    std::string industry;
    std::string currency = "USD";
    double price = 0.0;
    double changePct = 0.0;
    double marketCap = 0.0;
    double trailingPE = 0.0;
    double forwardPE = 0.0;
    double priceToBook = 0.0;
    double dividendYield = 0.0;
    double week52High = 0.0;
    double week52Low = 0.0;
    double volume = 0.0;
    bool hasLatestCandle = false;
    Candle latestCandle;
    std::vector<double> sparkline;
    std::string summary;
};

struct NewsItem {
    std::string title;
    std::string source;
    std::string publishedAt;
    std::string url;
    std::string symbol;
};

struct FilingItem {
    std::string form;         // 10-K, 10-Q, 8-K
    std::string filingDate;
    std::string reportDate;
    std::string accessionNumber;
    std::string primaryDocument;
    std::string url;
};

struct MacroIndicator {
    std::string id;           // e.g. FEDFUNDS, CPIAUCSL, UNRATE, T10Y2Y
    std::string name;
    std::string unit;
    double latestValue = 0.0;
    double previousValue = 0.0;
    std::string latestDate;
    std::string source;       // FRED or Yahoo Fallback
};

enum class StrategyType {
    MaCross50_200,
    RsiMeanReversion,
    BollingerBreakout,
    Momentum63d
};

struct BacktestConfig {
    StrategyType strategy = StrategyType::MaCross50_200;
    double initialCapital = 100000.0;
    double feeRate = 0.001;       // 0.1% per trade (commission + slippage)
    double slippageRate = 0.001;  // 0.1% per trade
    double inSampleRatio = 0.70;  // 70% In-Sample, 30% Out-of-Sample
};

struct BacktestMetrics {
    double totalReturnPct = 0.0;
    double cagrPct = 0.0;
    double sharpeRatio = 0.0;
    double maxDrawdownPct = 0.0;
    double winRatePct = 0.0;
    int tradeCount = 0;
};

struct EquityPoint {
    std::int64_t timestampSec = 0;
    double strategyEquity = 0.0;
    double buyHoldEquity = 0.0;
    bool isOutOfSample = false;
};

struct BacktestResult {
    std::string symbol;
    std::string strategyName;
    BacktestConfig config;
    BacktestMetrics fullStrategy;
    BacktestMetrics fullBuyHold;
    BacktestMetrics inSampleStrategy;
    BacktestMetrics outOfSampleStrategy;
    BacktestMetrics outOfSampleBuyHold;
    std::vector<EquityPoint> curve;
    std::string errorMessage;
};

} // namespace ft::domain
