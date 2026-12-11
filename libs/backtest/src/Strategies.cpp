#include "ft/backtest/IStrategy.h"

#include <cmath>
#include <limits>
#include <vector>

namespace ft::backtest {

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

std::vector<double> computeSma(const std::vector<ft::domain::Candle>& candles, int period) {
    const int n = static_cast<int>(candles.size());
    std::vector<double> out(n, kNaN);
    if (period <= 0 || n < period) {
        return out;
    }
    double sum = 0.0;
    for (int i = 0; i < n; ++i) {
        sum += candles[i].close;
        if (i >= period) {
            sum -= candles[i - period].close;
        }
        if (i >= period - 1) {
            out[i] = sum / static_cast<double>(period);
        }
    }
    return out;
}

std::vector<double> computeRsi(const std::vector<ft::domain::Candle>& candles, int period) {
    const int n = static_cast<int>(candles.size());
    std::vector<double> out(n, kNaN);
    if (period <= 0 || n <= period) {
        return out;
    }

    double avgGain = 0.0;
    double avgLoss = 0.0;
    for (int i = 1; i <= period; ++i) {
        const double diff = candles[i].close - candles[i - 1].close;
        if (diff > 0.0) avgGain += diff;
        else avgLoss -= diff;
    }
    avgGain /= static_cast<double>(period);
    avgLoss /= static_cast<double>(period);

    auto calcRsi = [](double gain, double loss) {
        if (loss <= 1e-12) return 100.0;
        const double rs = gain / loss;
        return 100.0 - (100.0 / (1.0 + rs));
    };

    out[period] = calcRsi(avgGain, avgLoss);
    for (int i = period + 1; i < n; ++i) {
        const double diff = candles[i].close - candles[i - 1].close;
        const double gain = diff > 0.0 ? diff : 0.0;
        const double loss = diff < 0.0 ? -diff : 0.0;
        avgGain = (avgGain * (period - 1) + gain) / static_cast<double>(period);
        avgLoss = (avgLoss * (period - 1) + loss) / static_cast<double>(period);
        out[i] = calcRsi(avgGain, avgLoss);
    }
    return out;
}

class MaCrossStrategy final : public IStrategy {
public:
    std::string name() const override { return "50/200 SMA Golden Cross"; }

    std::vector<double> generateTargetPositions(
        const std::vector<ft::domain::Candle>& candles) const override {
        const auto sma50 = computeSma(candles, 50);
        const auto sma200 = computeSma(candles, 200);
        std::vector<double> pos(candles.size(), 0.0);
        for (std::size_t i = 0; i < candles.size(); ++i) {
            if (!std::isnan(sma50[i]) && !std::isnan(sma200[i])) {
                pos[i] = (sma50[i] > sma200[i]) ? 1.0 : 0.0;
            }
        }
        return pos;
    }
};

class RsiMeanReversionStrategy final : public IStrategy {
public:
    std::string name() const override { return "RSI(14) Mean Reversion (30/70)"; }

    std::vector<double> generateTargetPositions(
        const std::vector<ft::domain::Candle>& candles) const override {
        const auto rsi = computeRsi(candles, 14);
        std::vector<double> pos(candles.size(), 0.0);
        double holding = 0.0;
        for (std::size_t i = 0; i < candles.size(); ++i) {
            if (!std::isnan(rsi[i])) {
                if (rsi[i] < 30.0) holding = 1.0;
                else if (rsi[i] > 70.0) holding = 0.0;
            }
            pos[i] = holding;
        }
        return pos;
    }
};

class BollingerBreakoutStrategy final : public IStrategy {
public:
    std::string name() const override { return "Bollinger(20, 2.0) Breakout"; }

    std::vector<double> generateTargetPositions(
        const std::vector<ft::domain::Candle>& candles) const override {
        const int period = 20;
        const auto sma = computeSma(candles, period);
        std::vector<double> pos(candles.size(), 0.0);
        double holding = 0.0;
        for (int i = period - 1; i < static_cast<int>(candles.size()); ++i) {
            double variance = 0.0;
            for (int j = i - period + 1; j <= i; ++j) {
                const double diff = candles[j].close - sma[i];
                variance += diff * diff;
            }
            const double stdev = std::sqrt(variance / static_cast<double>(period));
            const double upper = sma[i] + 2.0 * stdev;
            if (candles[i].close > upper) holding = 1.0;
            else if (candles[i].close < sma[i]) holding = 0.0;
            pos[i] = holding;
        }
        return pos;
    }
};

class Momentum63dStrategy final : public IStrategy {
public:
    std::string name() const override { return "63-Day Price Momentum"; }

    std::vector<double> generateTargetPositions(
        const std::vector<ft::domain::Candle>& candles) const override {
        constexpr std::size_t lookback = 63;
        std::vector<double> pos(candles.size(), 0.0);
        for (std::size_t i = lookback; i < candles.size(); ++i) {
            pos[i] = (candles[i].close > candles[i - lookback].close) ? 1.0 : 0.0;
        }
        return pos;
    }
};

} // namespace

std::unique_ptr<IStrategy> createStrategy(ft::domain::StrategyType type) {
    switch (type) {
        case ft::domain::StrategyType::MaCross50_200:
            return std::make_unique<MaCrossStrategy>();
        case ft::domain::StrategyType::RsiMeanReversion:
            return std::make_unique<RsiMeanReversionStrategy>();
        case ft::domain::StrategyType::BollingerBreakout:
            return std::make_unique<BollingerBreakoutStrategy>();
        case ft::domain::StrategyType::Momentum63d:
            return std::make_unique<Momentum63dStrategy>();
    }
    return std::make_unique<MaCrossStrategy>();
}

} // namespace ft::backtest
