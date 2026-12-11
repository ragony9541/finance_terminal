#pragma once

#include "ft/domain/MarketModels.h"
#include <string>
#include <vector>

namespace ft::domain {

struct BollingerSeries {
    std::vector<double> upper;
    std::vector<double> middle;
    std::vector<double> lower;
};

struct MacdSeries {
    std::vector<double> macd;
    std::vector<double> signal;
    std::vector<double> histogram;
};

struct SignalMarker {
    int barIndex = 0;
    bool isBullish = true; // true = green up triangle, false = red down triangle
    std::string label;
};

struct ScoreComponent {
    std::string name;
    int score = 0; // -100 .. +100
    std::string detail;
};

struct TechnicalScoreSummary {
    int overallScore = 0; // -100 .. +100
    std::string verdict;
    std::vector<ScoreComponent> components;
};

class Indicators {
public:
    static std::vector<double> sma(const std::vector<Candle>& candles, int period);
    static std::vector<double> ema(const std::vector<double>& values, int period);
    static BollingerSeries bollinger(const std::vector<Candle>& candles,
                                     int period = 20,
                                     double stdDevMult = 2.0);
    static std::vector<double> rsi(const std::vector<Candle>& candles, int period = 14);
    static MacdSeries macd(const std::vector<Candle>& candles,
                           int fastPeriod = 12,
                           int slowPeriod = 26,
                           int signalPeriod = 9);

    static std::vector<SignalMarker> detectSignals(const std::vector<Candle>& candles,
                                                   const std::vector<double>& sma50,
                                                   const std::vector<double>& sma200,
                                                   const std::vector<double>& rsi14);

    static TechnicalScoreSummary evaluateScoreMix(const std::vector<Candle>& candles,
                                                  const std::vector<double>& sma50,
                                                  const std::vector<double>& sma200,
                                                  const BollingerSeries& bb,
                                                  const std::vector<double>& rsi14,
                                                  const MacdSeries& macd);
};

} // namespace ft::domain
