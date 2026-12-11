#include "ft/domain/Command.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace ft::domain {

namespace {

std::string toUpperAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
}

std::vector<std::string> splitTokens(const std::string& input) {
    std::istringstream iss(input);
    std::vector<std::string> tokens;
    std::string token;
    while (iss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

std::string resolveKoreanOrCryptoAlias(const std::string& rawToken) {
    static const std::unordered_map<std::string, std::string> kAliases = {
        {"삼성전자", "005930.KS"},
        {"SK하이닉스", "000660.KS"},
        {"하이닉스", "000660.KS"},
        {"현대차", "005380.KS"},
        {"네이버", "035420.KS"},
        {"NAVER", "035420.KS"},
        {"카카오", "035720.KS"},
        {"KAKAO", "035720.KS"},
        {"LG에너지솔루션", "373220.KS"},
        {"코스피", "^KS11"},
        {"KOSPI", "^KS11"},
        {"코스닥", "^KQ11"},
        {"KOSDAQ", "^KQ11"},
        {"BTC", "BTCUSDT"},
        {"BTC/USDT", "BTCUSDT"},
        {"BTC-USD", "BTCUSDT"},
        {"ETH", "ETHUSDT"},
        {"ETH/USDT", "ETHUSDT"},
        {"ETH-USD", "ETHUSDT"},
        {"SOL", "SOLUSDT"},
        {"SOL/USDT", "SOLUSDT"},
        {"XRP", "XRPUSDT"}
    };

    if (auto it = kAliases.find(rawToken); it != kAliases.end()) {
        return it->second;
    }
    const std::string upper = toUpperAscii(rawToken);
    if (auto it = kAliases.find(upper); it != kAliases.end()) {
        return it->second;
    }
    return upper;
}

bool tryParseFunction(const std::string& upperToken, FunctionCode& outCode) {
    if (upperToken == "GP" || upperToken == "CHART") {
        outCode = FunctionCode::GP;
        return true;
    }
    if (upperToken == "DES" || upperToken == "INFO") {
        outCode = FunctionCode::DES;
        return true;
    }
    if (upperToken == "BT" || upperToken == "BTST" || upperToken == "BACKTEST") {
        outCode = FunctionCode::BT;
        return true;
    }
    if (upperToken == "WEI" || upperToken == "MARKETS") {
        outCode = FunctionCode::WEI;
        return true;
    }
    if (upperToken == "ECO" || upperToken == "MACRO") {
        outCode = FunctionCode::ECO;
        return true;
    }
    if (upperToken == "TOP" || upperToken == "N" || upperToken == "NEWS") {
        outCode = FunctionCode::TOP;
        return true;
    }
    if (upperToken == "CF" || upperToken == "FILINGS" || upperToken == "SEC") {
        outCode = FunctionCode::CF;
        return true;
    }
    if (upperToken == "MON" || upperToken == "WL" || upperToken == "WATCH" || upperToken == "WALL") {
        outCode = FunctionCode::MON;
        return true;
    }
    if (upperToken == "HELP" || upperToken == "?") {
        outCode = FunctionCode::HELP;
        return true;
    }
    return false;
}

bool isValidRangeToken(const std::string& upperToken, std::string& normalizedRange) {
    if (upperToken == "1D") { normalizedRange = "1d"; return true; }
    if (upperToken == "5D") { normalizedRange = "5d"; return true; }
    if (upperToken == "1M") { normalizedRange = "1mo"; return true; }
    if (upperToken == "3M") { normalizedRange = "3mo"; return true; }
    if (upperToken == "6M") { normalizedRange = "6mo"; return true; }
    if (upperToken == "1Y") { normalizedRange = "1y"; return true; }
    if (upperToken == "2Y") { normalizedRange = "2y"; return true; }
    if (upperToken == "5Y") { normalizedRange = "5y"; return true; }
    if (upperToken == "10Y") { normalizedRange = "10y"; return true; }
    return false;
}

} // namespace

AssetClass CommandParser::detectAssetClass(const std::string& normalizedSymbol) {
    if (normalizedSymbol.empty()) {
        return AssetClass::EquityUS;
    }
    if (normalizedSymbol[0] == '^') {
        return AssetClass::Index;
    }
    if (normalizedSymbol.size() >= 3) {
        const std::string tail3 = normalizedSymbol.substr(normalizedSymbol.size() - 3);
        if (tail3 == ".KS" || tail3 == ".KQ") {
            return AssetClass::EquityKR;
        }
    }
    if (normalizedSymbol.size() >= 4 &&
        normalizedSymbol.substr(normalizedSymbol.size() - 4) == "USDT") {
        return AssetClass::Crypto;
    }
    return AssetClass::EquityUS;
}

std::string CommandParser::functionToString(FunctionCode code) {
    switch (code) {
        case FunctionCode::GP: return "GP";
        case FunctionCode::DES: return "DES";
        case FunctionCode::BT: return "BT";
        case FunctionCode::WEI: return "WEI";
        case FunctionCode::ECO: return "ECO";
        case FunctionCode::TOP: return "TOP";
        case FunctionCode::CF: return "CF";
        case FunctionCode::MON: return "MON";
        case FunctionCode::HELP: return "HELP";
        case FunctionCode::INVALID: return "INVALID";
    }
    return "INVALID";
}

ParsedCommand CommandParser::parse(const std::string& input,
                                   const std::string& fallbackSymbol) {
    ParsedCommand result;
    result.rawInput = input;

    const auto tokens = splitTokens(input);
    if (tokens.empty()) {
        result.errorMessage = "Empty command. Type HELP for available commands.";
        return result;
    }

    // Single-token command: either standalone function (WEI, ECO, TOP, HELP, GP, DES, BT) or bare ticker (NVDA)
    if (tokens.size() == 1) {
        FunctionCode fn = FunctionCode::INVALID;
        const std::string upper0 = toUpperAscii(tokens[0]);
        if (tryParseFunction(upper0, fn)) {
            result.function = fn;
            if (fn == FunctionCode::GP || fn == FunctionCode::DES ||
                fn == FunctionCode::BT || fn == FunctionCode::CF) {
                result.symbol = resolveKoreanOrCryptoAlias(fallbackSymbol);
                result.displaySymbol = result.symbol;
                result.assetClass = detectAssetClass(result.symbol);
            }
            return result;
        }

        // Bare ticker -> default to GP (Graph Price)
        result.symbol = resolveKoreanOrCryptoAlias(tokens[0]);
        result.displaySymbol = result.symbol;
        result.assetClass = detectAssetClass(result.symbol);
        result.function = FunctionCode::GP;
        return result;
    }

    // Multi-token command: "<SYMBOL> <FUNCTION> [RANGE]"
    result.symbol = resolveKoreanOrCryptoAlias(tokens[0]);
    result.displaySymbol = result.symbol;
    result.assetClass = detectAssetClass(result.symbol);

    FunctionCode fn = FunctionCode::INVALID;
    if (!tryParseFunction(toUpperAscii(tokens[1]), fn)) {
        result.errorMessage = "Unknown function '" + tokens[1] + "'. Try GP, DES, BT, N, CF, WEI, ECO.";
        return result;
    }
    result.function = fn;

    if (tokens.size() >= 3) {
        std::string normalizedRange;
        if (isValidRangeToken(toUpperAscii(tokens[2]), normalizedRange)) {
            result.range = normalizedRange;
        }
    }

    if (result.function == FunctionCode::BT) {
        result.range = "10y";
    }

    return result;
}

} // namespace ft::domain
