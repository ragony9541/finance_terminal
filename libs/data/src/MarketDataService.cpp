#include "ft/data/MarketDataService.h"
#include "BinanceProvider.h"
#include "BinanceStreamClient.h"
#include "FinancialJuiceProvider.h"
#include "FredProvider.h"
#include "SecEdgarProvider.h"
#include "YahooProvider.h"
#include "YahooStreamClient.h"

#include <QNetworkAccessManager>

namespace ft::data {

MarketDataService::MarketDataService(QObject* parent)
    : QObject(parent),
      m_nam(new QNetworkAccessManager(this)),
      m_yahoo(new YahooProvider(m_nam, this)),
      m_yahooStream(new YahooStreamClient(this)),
      m_binance(new BinanceProvider(m_nam, this)),
      m_binanceStream(new BinanceStreamClient(this)),
      m_financialJuice(new FinancialJuiceProvider(m_nam, this)),
      m_fred(new FredProvider(m_nam, this)),
      m_sec(new SecEdgarProvider(m_nam, this)) {
    connect(m_binanceStream, &BinanceStreamClient::liveQuoteTick,
            this, &MarketDataService::liveQuoteReceived);
    connect(m_binanceStream, &BinanceStreamClient::liveCandleTick,
            this, &MarketDataService::liveCandleReceived);
    connect(m_binanceStream, &BinanceStreamClient::connectionStateChanged,
            this, &MarketDataService::streamConnectionChanged);
    connect(m_yahooStream, &YahooStreamClient::liveQuoteTick,
            this, &MarketDataService::liveQuoteReceived);
    connect(m_yahooStream, &YahooStreamClient::livePriceTick,
            this, &MarketDataService::liveEquityPriceReceived);
}

MarketDataService::~MarketDataService() = default;

void MarketDataService::startLiveStreams() {
    m_binanceStream->start();
    m_yahooStream->start();
}

void MarketDataService::stopLiveStreams() {
    m_binanceStream->stop();
    m_yahooStream->stop();
}

void MarketDataService::subscribeCryptoCandle(const std::string& symbol) {
    m_binanceStream->setActiveCandleSymbol(symbol);
}

void MarketDataService::subscribeEquitySymbols(const std::vector<std::string>& symbols) {
    m_yahooStream->subscribeSymbols(symbols);
}

void MarketDataService::requestPriceSeries(int windowId,
                                           const std::string& symbol,
                                           ft::domain::AssetClass assetClass,
                                           const std::string& range,
                                           bool forBacktest) {
    auto onSuccess = [this, windowId, forBacktest](ft::domain::PriceSeries series) {
        emit priceSeriesReady(windowId, std::move(series), forBacktest);
    };
    auto onError = [this, windowId](std::string err) {
        emit requestFailed(windowId, "PriceSeries", QString::fromStdString(err));
    };

    if (assetClass == ft::domain::AssetClass::Crypto) {
        const int limit = forBacktest ? 1000 : 365;
        m_binance->fetchKlines(symbol, limit, std::move(onSuccess), std::move(onError));
    } else {
        m_yahoo->fetchChart(symbol, range, std::move(onSuccess), std::move(onError));
    }
}

void MarketDataService::requestSecurityDescription(int windowId,
                                                   const std::string& symbol,
                                                   ft::domain::AssetClass assetClass) {
    auto onSuccess = [this, windowId](ft::domain::SecurityDescription desc) {
        emit descriptionReady(windowId, std::move(desc));
    };
    auto onError = [this, windowId](std::string err) {
        emit requestFailed(windowId, "DES", QString::fromStdString(err));
    };

    if (assetClass == ft::domain::AssetClass::Crypto) {
        m_binance->fetchDescription(symbol, std::move(onSuccess), std::move(onError));
    } else {
        m_yahoo->fetchDescription(symbol, std::move(onSuccess), std::move(onError));
    }
}

void MarketDataService::requestMarketOverview(int windowId) {
    auto onQuote = [this, windowId](ft::domain::Quote quote) {
        emit overviewQuoteReady(windowId, std::move(quote));
    };
    auto onError = [this, windowId](std::string err) {
        emit requestFailed(windowId, "WEI", QString::fromStdString(err));
    };

    m_yahoo->fetchOverviewQuotes(onQuote, onError);
    m_binance->fetchCryptoOverview(onQuote, onError);
}

void MarketDataService::requestWatchlistQuote(const std::string& symbol,
                                              ft::domain::AssetClass assetClass) {
    auto onErr = [](std::string) {};

    if (assetClass == ft::domain::AssetClass::Crypto) {
        m_binance->fetchKlines(
            symbol, 30,
            [this](ft::domain::PriceSeries series) {
                if (series.candles.empty()) return;
                ft::domain::Quote q;
                q.symbol = series.symbol;
                q.name = series.displayName;
                q.region = "CRYPTO";
                q.currency = "USDT";
                q.price = series.candles.back().close;
                const double prev = series.candles.size() >= 2
                                        ? series.candles[series.candles.size() - 2].close
                                        : series.candles.back().open;
                if (prev > 0.0) {
                    q.change = q.price - prev;
                    q.changePct = (q.change / prev) * 100.0;
                }
                q.sparkline.reserve(series.candles.size());
                for (const auto& c : series.candles) q.sparkline.push_back(c.close);
                emit watchlistQuoteReady(std::move(q));
            },
            std::move(onErr));
        return;
    }

    m_yahoo->fetchDescription(
        symbol,
        [this, assetClass](ft::domain::SecurityDescription desc) {
            ft::domain::Quote q;
            q.symbol = desc.symbol;
            q.name = desc.name;
            q.currency = desc.currency;
            q.price = desc.price;
            q.changePct = desc.changePct;
            q.sparkline = std::move(desc.sparkline);
            q.region = (assetClass == ft::domain::AssetClass::EquityKR) ? "KR" : "US";
            emit watchlistQuoteReady(std::move(q));
        },
        std::move(onErr));
}

void MarketDataService::requestMacroIndicators(int windowId) {
    m_fred->fetchMacroDashboard(
        [this, windowId](std::vector<ft::domain::MacroIndicator> items) {
            emit macroIndicatorsReady(windowId, std::move(items));
        },
        [this, windowId](std::string err) {
            emit requestFailed(windowId, "ECO", QString::fromStdString(err));
        });
}

void MarketDataService::requestNews(int windowId, const std::string& symbol) {
    if (symbol.empty()) {
        m_financialJuice->fetchBreakingNews(
            [this, windowId](std::vector<ft::domain::NewsItem> items) {
                emit newsReady(windowId, "FINANCIALJUICE LIVE", std::move(items));
            },
            [this, windowId](std::string err) {
                emit requestFailed(windowId, "FJ NEWS", QString::fromStdString(err));
            });
        return;
    }

    m_yahoo->fetchNews(
        symbol,
        [this, windowId, symbol](std::vector<ft::domain::NewsItem> items) {
            emit newsReady(windowId, symbol, std::move(items));
        },
        [this, windowId](std::string err) {
            emit requestFailed(windowId, "NEWS", QString::fromStdString(err));
        });
}

void MarketDataService::requestFilings(int windowId, const std::string& symbol) {
    m_sec->fetchFilings(
        symbol,
        [this, windowId, symbol](std::vector<ft::domain::FilingItem> items) {
            emit filingsReady(windowId, symbol, std::move(items));
        },
        [this, windowId](std::string err) {
            emit requestFailed(windowId, "SEC", QString::fromStdString(err));
        });
}

void MarketDataService::requestSymbolSearch(int windowId, const std::string& query) {
    m_yahoo->searchSymbols(
        query,
        [this, windowId](std::vector<ft::domain::SymbolSearchResult> results) {
            emit symbolSearchReady(windowId, std::move(results));
        },
        [](std::string) {});
}

} // namespace ft::data
