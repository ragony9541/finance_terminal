#pragma once

#include "ft/domain/MarketModels.h"
#include <string>

namespace ft::domain {

enum class FunctionCode {
    GP,      // Graph Price (Candlestick + 50/200 MA)
    DES,     // Security Description & Valuation
    BT,      // Backtest (10Y, fees/slippage, 70/30 OOS)
    WEI,     // World Equity Indices & Crypto Overview
    ECO,     // Macro Economic Dashboard (FRED / Rates)
    TOP,     // Top Market News / Security News (N)
    CF,      // Company Filings (SEC EDGAR)
    MON,     // Multi-Ticker Price Monitor / Watchlist Wall
    HELP,    // Command Reference
    INVALID
};

struct ParsedCommand {
    std::string rawInput;
    std::string symbol;         // Normalized symbol (e.g., NVDA, 005930.KS, BTCUSDT)
    std::string displaySymbol;  // Human-friendly label
    AssetClass assetClass = AssetClass::EquityUS;
    FunctionCode function = FunctionCode::INVALID;
    std::string range = "1y";   // Optional range override (1m, 3m, 6m, 1y, 5y, 10y)
    std::string errorMessage;

    bool isValid() const { return function != FunctionCode::INVALID; }
};

class CommandParser {
public:
    static ParsedCommand parse(const std::string& input,
                               const std::string& fallbackSymbol = "NVDA");
    static std::string functionToString(FunctionCode code);
    static AssetClass detectAssetClass(const std::string& normalizedSymbol);
};

} // namespace ft::domain
