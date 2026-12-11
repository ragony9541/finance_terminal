#pragma once

#include "ft/domain/MarketModels.h"
#include <QObject>
#include <QString>
#include <vector>

class QNetworkAccessManager;

namespace ft::data {

class YahooProvider;
class YahooStreamClient;
class BinanceProvider;
class BinanceStreamClient;
class FinancialJuiceProvider;
class FredProvider;
class SecEdgarProvider;

// Layer 2 Facade: UI never touches HTTP/WSS or provider details.
// Emits pure ft::domain structs on completion.
class MarketDataService : public QObject {
    Q_OBJECT
public:
    explicit MarketDataService(QObject* parent = nullptr);
    ~MarketDataService() override;

    void startLiveStreams();
    void stopLiveStreams();
    void subscribeCryptoCandle(const std::string& symbol);
    void subscribeEquitySymbols(const std::vector<std::string>& symbols);

    void requestPriceSeries(int windowId,
                            const std::string& symbol,
                            ft::domain::AssetClass assetClass,
                            const std::string& range,
                            bool forBacktest = false);

    void requestSecurityDescription(int windowId,
                                    const std::string& symbol,
                                    ft::domain::AssetClass assetClass);

    void requestMarketOverview(int windowId);
    void requestWatchlistQuote(const std::string& symbol, ft::domain::AssetClass assetClass);
    void requestMacroIndicators(int windowId);
    void requestNews(int windowId, const std::string& symbol);
    void requestFilings(int windowId, const std::string& symbol);
    void requestSymbolSearch(int windowId, const std::string& query);

signals:
    void priceSeriesReady(int windowId, ft::domain::PriceSeries series, bool forBacktest);
    void descriptionReady(int windowId, ft::domain::SecurityDescription desc);
    void overviewQuoteReady(int windowId, ft::domain::Quote quote);
    void watchlistQuoteReady(ft::domain::Quote quote);
    void liveQuoteReceived(ft::domain::Quote quote);
    void liveEquityPriceReceived(std::string symbol, double price, std::int64_t timestampSec,
                                 ft::domain::MarketSession session);
    void liveCandleReceived(std::string symbol, ft::domain::Candle candle);
    void streamConnectionChanged(bool connected);
    void macroIndicatorsReady(int windowId, std::vector<ft::domain::MacroIndicator> items);
    void newsReady(int windowId, std::string symbol, std::vector<ft::domain::NewsItem> items);
    void filingsReady(int windowId, std::string symbol, std::vector<ft::domain::FilingItem> items);
    void symbolSearchReady(int windowId, std::vector<ft::domain::SymbolSearchResult> results);
    void requestFailed(int windowId, QString context, QString errorMessage);

private:
    QNetworkAccessManager* m_nam = nullptr;
    YahooProvider* m_yahoo = nullptr;
    YahooStreamClient* m_yahooStream = nullptr;
    BinanceProvider* m_binance = nullptr;
    BinanceStreamClient* m_binanceStream = nullptr;
    FinancialJuiceProvider* m_financialJuice = nullptr;
    FredProvider* m_fred = nullptr;
    SecEdgarProvider* m_sec = nullptr;
};

} // namespace ft::data
