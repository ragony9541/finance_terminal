#include "ft/domain/Indicators.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

namespace ft::domain {

namespace {
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

std::string fmt1(double v) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << v;
    return oss.str();
}
} // namespace

std::vector<double> Indicators::sma(const std::vector<Candle>& candles, int period) {
    const int n = static_cast<int>(candles.size());
    std::vector<double> out(n, kNaN);
    if (period <= 0 || n < period) return out;

    double sum = 0.0;
    for (int i = 0; i < n; ++i) {
        sum += candles[i].close;
        if (i >= period) sum -= candles[i - period].close;
        if (i >= period - 1) out[i] = sum / static_cast<double>(period);
    }
    return out;
}

std::vector<double> Indicators::ema(const std::vector<double>& values, int period) {
    const int n = static_cast<int>(values.size());
    std::vector<double> out(n, kNaN);
    if (period <= 0 || n < period) return out;

    const double k = 2.0 / (static_cast<double>(period) + 1.0);
    int firstValid = -1;
    for (int i = 0; i < n; ++i) {
        if (!std::isnan(values[i])) {
            firstValid = i;
            break;
        }
    }
    if (firstValid < 0 || firstValid + period > n) return out;

    double sum = 0.0;
    for (int i = firstValid; i < firstValid + period; ++i) {
        sum += values[i];
    }
    double prev = sum / static_cast<double>(period);
    out[firstValid + period - 1] = prev;

    for (int i = firstValid + period; i < n; ++i) {
        if (std::isnan(values[i])) {
            out[i] = prev;
        } else {
            prev = values[i] * k + prev * (1.0 - k);
            out[i] = prev;
        }
    }
    return out;
}

BollingerSeries Indicators::bollinger(const std::vector<Candle>& candles,
                                      int period,
                                      double stdDevMult) {
    const int n = static_cast<int>(candles.size());
    BollingerSeries bb;
    bb.middle = sma(candles, period);
    bb.upper.assign(n, kNaN);
    bb.lower.assign(n, kNaN);
    if (period <= 1 || n < period) return bb;

    for (int i = period - 1; i < n; ++i) {
        double var = 0.0;
        for (int j = i - period + 1; j <= i; ++j) {
            const double diff = candles[j].close - bb.middle[i];
            var += diff * diff;
        }
        const double stdev = std::sqrt(var / static_cast<double>(period));
        bb.upper[i] = bb.middle[i] + stdDevMult * stdev;
        bb.lower[i] = bb.middle[i] - stdDevMult * stdev;
    }
    return bb;
}

std::vector<double> Indicators::rsi(const std::vector<Candle>& candles, int period) {
    const int n = static_cast<int>(candles.size());
    std::vector<double> out(n, kNaN);
    if (period <= 0 || n <= period) return out;

    double avgGain = 0.0;
    double avgLoss = 0.0;
    for (int i = 1; i <= period; ++i) {
        const double diff = candles[i].close - candles[i - 1].close;
        if (diff > 0.0) avgGain += diff;
        else avgLoss -= diff;
    }
    avgGain /= static_cast<double>(period);
    avgLoss /= static_cast<double>(period);

    auto calc = [](double g, double l) {
        if (l <= 1e-12) return 100.0;
        const double rs = g / l;
        return 100.0 - (100.0 / (1.0 + rs));
    };

    out[period] = calc(avgGain, avgLoss);
    for (int i = period + 1; i < n; ++i) {
        const double diff = candles[i].close - candles[i - 1].close;
        const double g = diff > 0.0 ? diff : 0.0;
        const double l = diff < 0.0 ? -diff : 0.0;
        avgGain = (avgGain * (period - 1) + g) / static_cast<double>(period);
        avgLoss = (avgLoss * (period - 1) + l) / static_cast<double>(period);
        out[i] = calc(avgGain, avgLoss);
    }
    return out;
}

MacdSeries Indicators::macd(const std::vector<Candle>& candles,
                            int fastPeriod,
                            int slowPeriod,
                            int signalPeriod) {
    const int n = static_cast<int>(candles.size());
    MacdSeries out;
    out.macd.assign(n, kNaN);
    out.signal.assign(n, kNaN);
    out.histogram.assign(n, kNaN);
    if (n < slowPeriod + signalPeriod) return out;

    std::vector<double> closes(n);
    for (int i = 0; i < n; ++i) closes[i] = candles[i].close;

    const auto fast = ema(closes, fastPeriod);
    const auto slow = ema(closes, slowPeriod);
    for (int i = 0; i < n; ++i) {
        if (!std::isnan(fast[i]) && !std::isnan(slow[i])) {
            out.macd[i] = fast[i] - slow[i];
        }
    }
    out.signal = ema(out.macd, signalPeriod);
    for (int i = 0; i < n; ++i) {
        if (!std::isnan(out.macd[i]) && !std::isnan(out.signal[i])) {
            out.histogram[i] = out.macd[i] - out.signal[i];
        }
    }
    return out;
}

std::vector<SignalMarker> Indicators::detectSignals(const std::vector<Candle>& candles,
                                                    const std::vector<double>& sma50,
                                                    const std::vector<double>& sma200,
                                                    const std::vector<double>& rsi14) {
    std::vector<SignalMarker> markers;
    const int n = static_cast<int>(candles.size());
    int lastRsiSignalBar = -20;

    for (int i = 1; i < n; ++i) {
        if (!std::isnan(sma50[i]) && !std::isnan(sma200[i]) &&
            !std::isnan(sma50[i - 1]) && !std::isnan(sma200[i - 1])) {
            if (sma50[i - 1] <= sma200[i - 1] && sma50[i] > sma200[i]) {
                markers.push_back({i, true, "GC"});
            } else if (sma50[i - 1] >= sma200[i - 1] && sma50[i] < sma200[i]) {
                markers.push_back({i, false, "DC"});
            }
        }
        if (i - lastRsiSignalBar >= 12 && !std::isnan(rsi14[i]) && !std::isnan(rsi14[i - 1])) {
            if (rsi14[i - 1] < 30.0 && rsi14[i] >= 30.0) {
                markers.push_back({i, true, "OS"});
                lastRsiSignalBar = i;
            } else if (rsi14[i - 1] > 70.0 && rsi14[i] <= 70.0) {
                markers.push_back({i, false, "OB"});
                lastRsiSignalBar = i;
            }
        }
    }
    return markers;
}

TechnicalScoreSummary Indicators::evaluateScoreMix(const std::vector<Candle>& candles,
                                                   const std::vector<double>& sma50,
                                                   const std::vector<double>& sma200,
                                                   const BollingerSeries& bb,
                                                   const std::vector<double>& rsi14,
                                                   const MacdSeries& macd) {
    TechnicalScoreSummary summary;
    if (candles.empty()) {
        summary.verdict = "NO DATA";
        return summary;
    }

    const int last = static_cast<int>(candles.size()) - 1;
    const double price = candles[last].close;

    // 1. Trend (SMA50 vs SMA200 + Price vs SMA50)
    int trendScore = 0;
    std::string trendDetail = "N/A";
    if (!std::isnan(sma50[last]) && !std::isnan(sma200[last])) {
        const bool golden = sma50[last] > sma200[last];
        const bool above50 = price > sma50[last];
        trendScore = (golden ? 50 : -50) + (above50 ? 40 : -40);
        trendDetail = golden ? (above50 ? "GOLDEN+" : "GOLDEN") : (above50 ? "REBOUND" : "DEATH");
    } else if (!std::isnan(sma50[last])) {
        trendScore = price > sma50[last] ? 45 : -45;
        trendDetail = price > sma50[last] ? ">SMA50" : "<SMA50";
    }
    summary.components.push_back({"TREND", trendScore, trendDetail});

    // 2. RSI(14)
    int rsiScore = 0;
    std::string rsiDetail = "N/A";
    if (!std::isnan(rsi14[last])) {
        const double r = rsi14[last];
        if (r < 30.0) { rsiScore = 75; rsiDetail = fmt1(r) + " 과매도"; }
        else if (r > 70.0) { rsiScore = -70; rsiDetail = fmt1(r) + " 과매수"; }
        else if (r >= 55.0) { rsiScore = 35; rsiDetail = fmt1(r) + " 강세"; }
        else if (r <= 45.0) { rsiScore = -35; rsiDetail = fmt1(r) + " 약세"; }
        else { rsiScore = 0; rsiDetail = fmt1(r) + " 중립"; }
    }
    summary.components.push_back({"RSI", rsiScore, rsiDetail});

    // 3. MACD
    int macdScore = 0;
    std::string macdDetail = "N/A";
    if (!std::isnan(macd.histogram[last])) {
        const double h = macd.histogram[last];
        const double prevH = (last > 0 && !std::isnan(macd.histogram[last - 1])) ? macd.histogram[last - 1] : h;
        const bool rising = h > prevH;
        if (h > 0.0) {
            macdScore = rising ? 80 : 40;
            macdDetail = rising ? "상승 가속" : "상승 둔화";
        } else {
            macdScore = rising ? -30 : -80;
            macdDetail = rising ? "하락 둔화" : "하락 가속";
        }
    }
    summary.components.push_back({"MACD", macdScore, macdDetail});

    // 4. Bollinger Band position
    int bbScore = 0;
    std::string bbDetail = "N/A";
    if (!std::isnan(bb.upper[last]) && !std::isnan(bb.lower[last]) && bb.upper[last] > bb.lower[last]) {
        const double pctB = (price - bb.lower[last]) / (bb.upper[last] - bb.lower[last]);
        if (pctB > 0.95) { bbScore = -55; bbDetail = "상단 돌파(과열)"; }
        else if (pctB < 0.05) { bbScore = 65; bbDetail = "하단 터치(반등)"; }
        else if (pctB >= 0.5) { bbScore = 30; bbDetail = "중단 위"; }
        else { bbScore = -30; bbDetail = "중단 아래"; }
    }
    summary.components.push_back({"BOLL", bbScore, bbDetail});

    // 5. 20-Day Momentum
    int momScore = 0;
    std::string momDetail = "N/A";
    if (last >= 20 && candles[last - 20].close > 0.0) {
        const double ret20 = ((price - candles[last - 20].close) / candles[last - 20].close) * 100.0;
        momScore = std::clamp(static_cast<int>(ret20 * 5.0), -100, 100);
        momDetail = (ret20 >= 0 ? "+" : "") + fmt1(ret20) + "%";
    }
    summary.components.push_back({"MOM20", momScore, momDetail});

    int sum = 0;
    for (const auto& c : summary.components) sum += c.score;
    summary.overallScore = sum / static_cast<int>(summary.components.size());

    if (summary.overallScore >= 45) summary.verdict = "STRONG BULL (강한 상승)";
    else if (summary.overallScore >= 15) summary.verdict = "BULLISH (상승 우위)";
    else if (summary.overallScore <= -45) summary.verdict = "STRONG BEAR (강한 하락)";
    else if (summary.overallScore <= -15) summary.verdict = "BEARISH (하락 우위)";
    else summary.verdict = "NEUTRAL (중립/관망)";

    return summary;
}

} // namespace ft::domain
