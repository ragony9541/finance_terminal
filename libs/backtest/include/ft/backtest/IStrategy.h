#pragma once

#include "ft/domain/MarketModels.h"
#include <memory>
#include <string>
#include <vector>

namespace ft::backtest {

// Pure strategy interface:
// Returns target position (0.0 = cash, 1.0 = long) decided at the close of bar i.
// BacktestEngine executes transitions on bar i+1 open to prevent look-ahead bias.
class IStrategy {
public:
    virtual ~IStrategy() = default;
    virtual std::string name() const = 0;
    virtual std::vector<double> generateTargetPositions(
        const std::vector<ft::domain::Candle>& candles) const = 0;
};

std::unique_ptr<IStrategy> createStrategy(ft::domain::StrategyType type);

} // namespace ft::backtest
