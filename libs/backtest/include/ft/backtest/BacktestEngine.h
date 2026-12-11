#pragma once

#include "ft/domain/MarketModels.h"

namespace ft::backtest {

class BacktestEngine {
public:
    static ft::domain::BacktestResult run(const ft::domain::PriceSeries& series,
                                          const ft::domain::BacktestConfig& config);
};

} // namespace ft::backtest
