#include "ft/backtest/BacktestEngine.h"
#include "ft/backtest/IStrategy.h"
#include "ft/domain/Logger.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace ft::backtest {

namespace {

ft::domain::BacktestMetrics computeMetrics(const std::vector<double>& equity,
                                           int tradeCount,
                                           int winningTrades) {
    ft::domain::BacktestMetrics m;
    m.tradeCount = tradeCount;
    if (equity.size() < 2 || equity.front() <= 0.0) {
        return m;
    }

    const double startVal = equity.front();
    const double endVal = equity.back();
    m.totalReturnPct = ((endVal / startVal) - 1.0) * 100.0;

    const double years = static_cast<double>(equity.size() - 1) / 252.0;
    if (years > 0.0 && endVal > 0.0) {
        m.cagrPct = (std::pow(endVal / startVal, 1.0 / years) - 1.0) * 100.0;
    }

    // Daily returns & Max Drawdown
    double peak = equity.front();
    double maxDd = 0.0;
    std::vector<double> dailyReturns;
    dailyReturns.reserve(equity.size() - 1);

    for (std::size_t i = 1; i < equity.size(); ++i) {
        if (equity[i] > peak) peak = equity[i];
        if (peak > 0.0) {
            const double dd = (equity[i] - peak) / peak;
            if (dd < maxDd) maxDd = dd;
        }
        if (equity[i - 1] > 0.0) {
            dailyReturns.push_back((equity[i] - equity[i - 1]) / equity[i - 1]);
        }
    }
    m.maxDrawdownPct = maxDd * 100.0;

    if (dailyReturns.size() >= 2) {
        double mean = 0.0;
        for (double r : dailyReturns) mean += r;
        mean /= static_cast<double>(dailyReturns.size());

        double var = 0.0;
        for (double r : dailyReturns) {
            const double diff = r - mean;
            var += diff * diff;
        }
        const double stdev = std::sqrt(var / static_cast<double>(dailyReturns.size() - 1));
        if (stdev > 1e-12) {
            m.sharpeRatio = (mean / stdev) * std::sqrt(252.0);
        }
    }

    if (tradeCount > 0) {
        m.winRatePct = (static_cast<double>(winningTrades) / static_cast<double>(tradeCount)) * 100.0;
    }
    return m;
}

} // namespace

ft::domain::BacktestResult BacktestEngine::run(const ft::domain::PriceSeries& series,
                                               const ft::domain::BacktestConfig& config) {
    ft::domain::BacktestResult result;
    result.symbol = series.symbol;
    result.config = config;

    const auto& candles = series.candles;
    if (candles.size() < 60) {
        result.errorMessage = "Insufficient price history (need at least 60 bars).";
        return result;
    }

    auto strategy = createStrategy(config.strategy);
    result.strategyName = strategy->name();

    const auto targetPos = strategy->generateTargetPositions(candles);
    const std::size_t n = candles.size();
    const std::size_t splitIdx = std::clamp<std::size_t>(
        static_cast<std::size_t>(static_cast<double>(n) * config.inSampleRatio),
        1, n - 1);

    const double totalCostRate = config.feeRate + config.slippageRate;

    double cash = config.initialCapital;
    double shares = 0.0;
    double entryPrice = 0.0;
    double currentPos = 0.0;

    // Buy & Hold baseline (enter on bar 0 open with same cost model)
    const double bhEntryPrice = (candles[0].open > 0.0 ? candles[0].open : candles[0].close) * (1.0 + totalCostRate);
    const double bhShares = config.initialCapital / bhEntryPrice;

    std::vector<double> stratEq(n, config.initialCapital);
    std::vector<double> bhEq(n, config.initialCapital);

    int totalTrades = 0, totalWins = 0;
    int isTrades = 0, isWins = 0;
    int oosTrades = 0, oosWins = 0;

    result.curve.reserve(n);

    for (std::size_t i = 0; i < n; ++i) {
        // Execute previous bar's signal on current bar's OPEN (next-bar fill, zero look-ahead)
        if (i > 0) {
            const double desiredPos = targetPos[i - 1];
            const double openPrice = candles[i].open > 0.0 ? candles[i].open : candles[i].close;

            if (desiredPos > 0.5 && currentPos < 0.5) {
                // Enter long
                const double fillPrice = openPrice * (1.0 + totalCostRate);
                shares = cash / fillPrice;
                cash = 0.0;
                entryPrice = fillPrice;
                currentPos = 1.0;
            } else if (desiredPos < 0.5 && currentPos > 0.5) {
                // Exit long
                const double fillPrice = openPrice * (1.0 - totalCostRate);
                cash = shares * fillPrice;
                shares = 0.0;
                currentPos = 0.0;

                const bool isWin = fillPrice > entryPrice;
                ++totalTrades;
                if (isWin) ++totalWins;
                if (i < splitIdx) {
                    ++isTrades;
                    if (isWin) ++isWins;
                } else {
                    ++oosTrades;
                    if (isWin) ++oosWins;
                }
            }
        }

        const double closePrice = candles[i].close;
        stratEq[i] = cash + shares * closePrice;
        bhEq[i] = bhShares * closePrice;

        ft::domain::EquityPoint pt;
        pt.timestampSec = candles[i].timestampSec;
        pt.strategyEquity = stratEq[i];
        pt.buyHoldEquity = bhEq[i];
        pt.isOutOfSample = (i >= splitIdx);
        result.curve.push_back(pt);
    }

    // Slice equity arrays for In-Sample (0..splitIdx-1) and Out-of-Sample (splitIdx..n-1)
    std::vector<double> isStrat(stratEq.begin(), stratEq.begin() + static_cast<std::ptrdiff_t>(splitIdx));
    std::vector<double> oosStrat(stratEq.begin() + static_cast<std::ptrdiff_t>(splitIdx), stratEq.end());
    std::vector<double> oosBh(bhEq.begin() + static_cast<std::ptrdiff_t>(splitIdx), bhEq.end());

    result.fullStrategy = computeMetrics(stratEq, totalTrades, totalWins);
    result.fullBuyHold = computeMetrics(bhEq, 1, bhEq.back() > bhEq.front() ? 1 : 0);
    result.inSampleStrategy = computeMetrics(isStrat, isTrades, isWins);
    result.outOfSampleStrategy = computeMetrics(oosStrat, oosTrades, oosWins);
    result.outOfSampleBuyHold = computeMetrics(oosBh, 1, oosBh.back() > oosBh.front() ? 1 : 0);

    ft::domain::Logger::log(
        ft::domain::LogCategory::BT,
        ft::domain::LogLevel::Info,
        "Backtest complete for " + series.symbol + " [" + result.strategyName +
            "] bars=" + std::to_string(n) + " trades=" + std::to_string(totalTrades));

    return result;
}

} // namespace ft::backtest
