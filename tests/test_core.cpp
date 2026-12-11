#include "ft/backtest/BacktestEngine.h"
#include "ft/domain/Command.h"
#include "ft/domain/Indicators.h"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace ft::domain;
using namespace ft::backtest;

static void testCommandParser() {
    auto cmd1 = CommandParser::parse("NVDA GP");
    assert(cmd1.isValid());
    assert(cmd1.symbol == "NVDA");
    assert(cmd1.function == FunctionCode::GP);
    assert(cmd1.assetClass == AssetClass::EquityUS);

    auto cmd2 = CommandParser::parse("삼성전자 BT");
    assert(cmd2.isValid());
    assert(cmd2.symbol == "005930.KS");
    assert(cmd2.function == FunctionCode::BT);
    assert(cmd2.assetClass == AssetClass::EquityKR);
    assert(cmd2.range == "10y");

    auto cmd3 = CommandParser::parse("BTC GP 5Y");
    assert(cmd3.isValid());
    assert(cmd3.symbol == "BTCUSDT");
    assert(cmd3.function == FunctionCode::GP);
    assert(cmd3.assetClass == AssetClass::Crypto);
    assert(cmd3.range == "5y");

    auto cmd4 = CommandParser::parse("WEI");
    assert(cmd4.isValid());
    assert(cmd4.function == FunctionCode::WEI);

    auto cmd5 = CommandParser::parse("AAPL");
    assert(cmd5.isValid());
    assert(cmd5.symbol == "AAPL");
    assert(cmd5.function == FunctionCode::GP);

    std::cout << "[PASS] CommandParser tests\n";
}

static void testBacktestEngine() {
    PriceSeries series;
    series.symbol = "SYNTH";
    series.candles.reserve(400);

    // Deterministic synthetic uptrend + pullback
    for (int i = 0; i < 400; ++i) {
        Candle c;
        c.timestampSec = 1700000000 + static_cast<std::int64_t>(i) * 86400;
        const double base = 100.0 + i * 0.25 + 8.0 * std::sin(i * 0.08);
        c.open = base;
        c.high = base + 1.5;
        c.low = base - 1.5;
        c.close = base + 0.2;
        c.volume = 1000000.0;
        series.candles.push_back(c);
    }

    BacktestConfig cfg;
    cfg.strategy = StrategyType::MaCross50_200;
    cfg.feeRate = 0.0005;
    cfg.slippageRate = 0.0005;
    cfg.inSampleRatio = 0.70;

    const auto res = BacktestEngine::run(series, cfg);
    assert(res.errorMessage.empty());
    assert(res.curve.size() == 400);
    assert(res.fullBuyHold.totalReturnPct > 0.0);
    assert(!res.curve.front().isOutOfSample);
    assert(res.curve.back().isOutOfSample);

    std::cout << "[PASS] BacktestEngine tests (BH=" << res.fullBuyHold.totalReturnPct
              << "%, Strat=" << res.fullStrategy.totalReturnPct << "%)\n";

    // Indicator & SCORE MIX unit tests
    const auto sma50 = Indicators::sma(series.candles, 50);
    const auto sma200 = Indicators::sma(series.candles, 200);
    const auto bb = Indicators::bollinger(series.candles, 20, 2.0);
    const auto rsi14 = Indicators::rsi(series.candles, 14);
    const auto macd = Indicators::macd(series.candles, 12, 26, 9);
    const auto score = Indicators::evaluateScoreMix(series.candles, sma50, sma200, bb, rsi14, macd);
    assert(score.components.size() == 5);
    assert(score.overallScore >= -100 && score.overallScore <= 100);
    assert(!score.verdict.empty());
    std::cout << "[PASS] Indicators & ScoreMix tests (score=" << score.overallScore
              << ", verdict=" << score.verdict << ")\n";
}

int main() {
    testCommandParser();
    testBacktestEngine();
    std::cout << "ALL CORE UNIT TESTS PASSED.\n";
    return 0;
}
