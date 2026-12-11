#include "YahooProvider.h"
#include "ft/domain/Command.h"
#include "ft/domain/Logger.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>
#include <QXmlStreamReader>
#include <algorithm>

namespace ft::data {

namespace {

QNetworkRequest makeYahooRequest(const QUrl& url) {
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  "Mozilla/5.0 (Windows NT 10.0; ARM64) AppleWebKit/537.36 FinanceTerminal/0.1");
    req.setTransferTimeout(12000);
    return req;
}

struct OverviewSeed {
    const char* symbol;
    const char* name;
    const char* region;
};

const std::vector<OverviewSeed> kOverviewSeeds = {
    {"^GSPC",    "S&P 500",       "US"},
    {"^IXIC",    "NASDAQ Comp",   "US"},
    {"^DJI",     "Dow Jones",     "US"},
    {"^KS11",    "KOSPI",         "KR"},
    {"^KQ11",    "KOSDAQ",        "KR"},
    {"^N225",    "Nikkei 225",    "ASIA"},
    {"^GDAXI",   "DAX",           "EU"},
    {"KRW=X",    "USD/KRW",       "FX"},
    {"DX-Y.NYB", "US Dollar Idx", "FX"},
    {"^TNX",     "US 10Y Yield",  "RATES"},
    {"GC=F",     "Gold Futures",  "CMDTY"},
    {"CL=F",     "WTI Crude",     "CMDTY"}
};

} // namespace

YahooProvider::YahooProvider(QNetworkAccessManager* nam, QObject* parent)
    : QObject(parent), m_nam(nam) {}

void YahooProvider::fetchChart(const std::string& symbol,
                               const std::string& range,
                               std::function<void(ft::domain::PriceSeries)> onSuccess,
                               std::function<void(std::string)> onError) {
    const std::string normRange = range.empty() ? "1y" : range;
    const bool isIntraday = (normRange == "1d" || normRange == "5d");

    QUrl url(QString("https://query1.finance.yahoo.com/v8/finance/chart/%1")
                 .arg(QString::fromStdString(symbol)));
    QUrlQuery q;
    q.addQueryItem("range", QString::fromStdString(normRange));
    q.addQueryItem("interval", isIntraday ? "5m" : "1d");
    q.addQueryItem("includePrePost", "true");
    url.setQuery(q);

    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Yahoo chart GET " + symbol + " range=" + normRange +
                                (isIntraday ? " (5m pre/post)" : " (1d)"));

    QNetworkReply* reply = m_nam->get(makeYahooRequest(url));
    connect(reply, &QNetworkReply::finished, this, [reply, symbol, isIntraday, onSuccess, onError]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            onError("Yahoo chart error (" + symbol + "): " + reply->errorString().toStdString());
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        const QJsonArray results = doc.object().value("chart").toObject().value("result").toArray();
        if (results.isEmpty()) {
            onError("Yahoo returned no chart data for " + symbol);
            return;
        }

        const QJsonObject r = results.first().toObject();
        const QJsonObject meta = r.value("meta").toObject();
        const QJsonArray timestamps = r.value("timestamp").toArray();
        const QJsonObject quote = r.value("indicators").toObject()
                                      .value("quote").toArray().first().toObject();
        const QJsonArray opens = quote.value("open").toArray();
        const QJsonArray highs = quote.value("high").toArray();
        const QJsonArray lows = quote.value("low").toArray();
        const QJsonArray closes = quote.value("close").toArray();
        const QJsonArray volumes = quote.value("volume").toArray();

        const int gmtOffsetSec = meta.value("gmtoffset").toInt(-18000);
        const auto assetClass = ft::domain::CommandParser::detectAssetClass(symbol);

        auto classifySession = [&](std::int64_t tsSec) -> ft::domain::MarketSession {
            if (!isIntraday || assetClass != ft::domain::AssetClass::EquityUS) {
                return ft::domain::MarketSession::Regular;
            }
            std::int64_t localSec = (tsSec + gmtOffsetSec) % 86400;
            if (localSec < 0) localSec += 86400;
            const int mins = static_cast<int>(localSec / 60);
            if (mins >= 240 && mins < 570)  return ft::domain::MarketSession::Pre;       // 04:00 - 09:30 ET
            if (mins >= 570 && mins < 960)  return ft::domain::MarketSession::Regular;   // 09:30 - 16:00 ET
            if (mins >= 960 && mins < 1200) return ft::domain::MarketSession::After;     // 16:00 - 20:00 ET
            return ft::domain::MarketSession::Overnight;                                 // 20:00 - 04:00 ET
        };

        ft::domain::PriceSeries series;
        series.symbol = symbol;
        series.displayName = meta.value("shortName").toString(QString::fromStdString(symbol)).toStdString();
        series.currency = meta.value("currency").toString("USD").toStdString();
        series.assetClass = assetClass;
        series.isIntraday = isIntraday;
        series.regularMarketPrice = meta.value("regularMarketPrice").toDouble(0.0);
        series.regularPreviousClose = meta.value("previousClose").toDouble(
            meta.value("chartPreviousClose").toDouble(0.0));
        series.candles.reserve(timestamps.size());

        for (int i = 0; i < timestamps.size(); ++i) {
            if (closes[i].isNull() || opens[i].isNull()) {
                continue;
            }
            ft::domain::Candle c;
            c.timestampSec = static_cast<std::int64_t>(timestamps[i].toDouble());
            c.open = opens[i].toDouble();
            c.high = highs[i].isNull() ? c.open : highs[i].toDouble();
            c.low = lows[i].isNull() ? c.open : lows[i].toDouble();
            c.close = closes[i].toDouble();
            c.volume = volumes[i].isNull() ? 0.0 : volumes[i].toDouble();
            c.session = classifySession(c.timestampSec);
            if (c.close > 0.0) {
                series.candles.push_back(c);
            }
        }

        if (series.candles.empty()) {
            onError("No valid candles parsed for " + symbol);
            return;
        }

        // Determine active session & extended-hours price
        const auto& lastBar = series.candles.back();
        series.activeSession = lastBar.session;
        if (isIntraday && lastBar.session != ft::domain::MarketSession::Regular) {
            series.extendedPrice = lastBar.close;
        } else {
            const double postP = meta.value("postMarketPrice").toDouble(0.0);
            const double preP = meta.value("preMarketPrice").toDouble(0.0);
            if (postP > 0.0) {
                series.extendedPrice = postP;
                series.activeSession = ft::domain::MarketSession::After;
            } else if (preP > 0.0) {
                series.extendedPrice = preP;
                series.activeSession = ft::domain::MarketSession::Pre;
            }
        }

        onSuccess(std::move(series));
    });
}

void YahooProvider::fetchDescription(const std::string& symbol,
                                     std::function<void(ft::domain::SecurityDescription)> onSuccess,
                                     std::function<void(std::string)> onError) {
    // Use lightweight 1mo chart meta + bars so we get live regularMarketPrice,
    // accurate 1-day previous close, today's intraday OHLCV candle, and 1mo sparkline.
    QUrl url(QString("https://query1.finance.yahoo.com/v8/finance/chart/%1")
                 .arg(QString::fromStdString(symbol)));
    QUrlQuery q;
    q.addQueryItem("range", "1mo");
    q.addQueryItem("interval", "1d");
    url.setQuery(q);

    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Yahoo live quote/DES GET " + symbol);

    QNetworkReply* reply = m_nam->get(makeYahooRequest(url));
    connect(reply, &QNetworkReply::finished, this, [reply, symbol, onSuccess, onError]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            onError("Yahoo DES error (" + symbol + "): " + reply->errorString().toStdString());
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        const QJsonArray results = doc.object().value("chart").toObject().value("result").toArray();
        if (results.isEmpty()) {
            onError("No security description data for " + symbol);
            return;
        }

        const QJsonObject r = results.first().toObject();
        const QJsonObject meta = r.value("meta").toObject();
        const QJsonArray timestamps = r.value("timestamp").toArray();
        const QJsonObject quoteObj = r.value("indicators").toObject()
                                         .value("quote").toArray().first().toObject();
        const QJsonArray opens = quoteObj.value("open").toArray();
        const QJsonArray highs = quoteObj.value("high").toArray();
        const QJsonArray lows = quoteObj.value("low").toArray();
        const QJsonArray closes = quoteObj.value("close").toArray();
        const QJsonArray volumes = quoteObj.value("volume").toArray();

        // Collect valid daily bars for accurate 1-day prev close & latest intraday candle
        std::vector<ft::domain::Candle> recentBars;
        for (int i = 0; i < timestamps.size(); ++i) {
            if (closes[i].isNull()) continue;
            ft::domain::Candle c;
            c.timestampSec = static_cast<std::int64_t>(timestamps[i].toDouble());
            c.close = closes[i].toDouble();
            c.open = opens[i].isNull() ? c.close : opens[i].toDouble();
            c.high = highs[i].isNull() ? c.close : highs[i].toDouble();
            c.low = lows[i].isNull() ? c.close : lows[i].toDouble();
            c.volume = volumes[i].isNull() ? 0.0 : volumes[i].toDouble();
            if (c.close > 0.0) recentBars.push_back(c);
        }

        ft::domain::SecurityDescription desc;
        desc.symbol = symbol;
        desc.name = meta.value("longName").toString(
                        meta.value("shortName").toString(QString::fromStdString(symbol))).toStdString();
        desc.exchange = meta.value("fullExchangeName").toString(
                            meta.value("exchangeName").toString("N/A")).toStdString();
        desc.sector = meta.value("instrumentType").toString("EQUITY").toStdString();
        desc.currency = meta.value("currency").toString("USD").toStdString();
        desc.price = meta.value("regularMarketPrice").toDouble();
        desc.week52High = meta.value("fiftyTwoWeekHigh").toDouble();
        desc.week52Low = meta.value("fiftyTwoWeekLow").toDouble();
        desc.volume = meta.value("regularMarketVolume").toDouble();

        double prevClose = meta.value("previousClose").toDouble(0.0);
        if (prevClose <= 0.0 && recentBars.size() >= 2) {
            prevClose = recentBars[recentBars.size() - 2].close;
        }
        if (prevClose <= 0.0) {
            prevClose = meta.value("chartPreviousClose").toDouble(0.0);
        }
        if (prevClose > 0.0 && desc.price > 0.0) {
            desc.changePct = ((desc.price - prevClose) / prevClose) * 100.0;
        }

        if (!recentBars.empty()) {
            desc.sparkline.reserve(recentBars.size());
            for (const auto& b : recentBars) {
                desc.sparkline.push_back(b.close);
            }
            desc.latestCandle = recentBars.back();
            if (desc.price > 0.0) {
                desc.latestCandle.close = desc.price;
                desc.latestCandle.high = std::max(desc.latestCandle.high, desc.price);
                desc.latestCandle.low = std::min(desc.latestCandle.low, desc.price);
                desc.sparkline.back() = desc.price;
            }
            if (desc.volume > 0.0) {
                desc.latestCandle.volume = desc.volume;
            }
            desc.hasLatestCandle = true;
        }

        desc.summary = "Instrument: " + desc.sector + " | Exchange: " + desc.exchange +
                       " | Currency: " + desc.currency +
                       "\nData Source: Yahoo Finance Live Feed (10s auto-refresh).";

        onSuccess(std::move(desc));
    });
}

void YahooProvider::fetchOverviewQuotes(std::function<void(ft::domain::Quote)> onEachQuote,
                                        std::function<void(std::string)> onError) {
    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Fetching WEI global market overview (" +
                                std::to_string(kOverviewSeeds.size()) + " symbols)");

    for (const auto& seed : kOverviewSeeds) {
        QUrl url(QString("https://query1.finance.yahoo.com/v8/finance/chart/%1")
                     .arg(QString::fromUtf8(seed.symbol)));
        QUrlQuery q;
        q.addQueryItem("range", "5d");
        q.addQueryItem("interval", "1d");
        url.setQuery(q);

        QNetworkReply* reply = m_nam->get(makeYahooRequest(url));
        connect(reply, &QNetworkReply::finished, this, [reply, seed, onEachQuote, onError]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                onError(std::string("WEI quote error (") + seed.symbol + "): " +
                        reply->errorString().toStdString());
                return;
            }

            const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            const QJsonArray results = doc.object().value("chart").toObject().value("result").toArray();
            if (results.isEmpty()) return;

            const QJsonObject r = results.first().toObject();
            const QJsonObject meta = r.value("meta").toObject();
            const QJsonArray closes = r.value("indicators").toObject()
                                          .value("quote").toArray().first().toObject()
                                          .value("close").toArray();
            std::vector<double> validCloses;
            for (const auto& v : closes) {
                if (!v.isNull() && v.toDouble() > 0.0) validCloses.push_back(v.toDouble());
            }

            ft::domain::Quote quote;
            quote.symbol = seed.symbol;
            quote.name = seed.name;
            quote.region = seed.region;
            quote.currency = meta.value("currency").toString("USD").toStdString();
            quote.price = meta.value("regularMarketPrice").toDouble();
            double prev = meta.value("previousClose").toDouble(0.0);
            if (prev <= 0.0 && validCloses.size() >= 2) {
                prev = validCloses[validCloses.size() - 2];
            }
            if (prev <= 0.0) {
                prev = meta.value("chartPreviousClose").toDouble(0.0);
            }
            if (prev > 0.0) {
                quote.change = quote.price - prev;
                quote.changePct = (quote.change / prev) * 100.0;
            }
            onEachQuote(std::move(quote));
        });
    }
}

void YahooProvider::fetchNews(const std::string& symbol,
                              std::function<void(std::vector<ft::domain::NewsItem>)> onSuccess,
                              std::function<void(std::string)> onError) {
    const std::string querySym = symbol.empty() ? "^GSPC,NVDA,AAPL,MSFT,BTC-USD" : symbol;
    QUrl url("https://feeds.finance.yahoo.com/rss/2.0/headline");
    QUrlQuery q;
    q.addQueryItem("s", QString::fromStdString(querySym));
    q.addQueryItem("region", "US");
    q.addQueryItem("lang", "en-US");
    url.setQuery(q);

    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Yahoo RSS News GET " + querySym);

    QNetworkReply* reply = m_nam->get(makeYahooRequest(url));
    connect(reply, &QNetworkReply::finished, this, [reply, symbol, onSuccess, onError]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            onError("Yahoo News error: " + reply->errorString().toStdString());
            return;
        }

        std::vector<ft::domain::NewsItem> items;
        QXmlStreamReader xml(reply->readAll());
        bool inItem = false;
        ft::domain::NewsItem current;

        while (!xml.atEnd()) {
            xml.readNext();
            if (xml.isStartElement()) {
                const QString tag = xml.name().toString();
                if (tag == "item") {
                    inItem = true;
                    current = ft::domain::NewsItem{};
                    current.source = "Yahoo Finance";
                    current.symbol = symbol.empty() ? "TOP" : symbol;
                } else if (inItem) {
                    if (tag == "title") current.title = xml.readElementText().toStdString();
                    else if (tag == "link") current.url = xml.readElementText().toStdString();
                    else if (tag == "pubDate") current.publishedAt = xml.readElementText().toStdString();
                }
            } else if (xml.isEndElement() && xml.name().toString() == "item") {
                inItem = false;
                if (!current.title.empty()) {
                    items.push_back(current);
                }
                if (items.size() >= 30) break;
            }
        }

        onSuccess(std::move(items));
    });
}

void YahooProvider::searchSymbols(
    const std::string& query,
    std::function<void(std::vector<ft::domain::SymbolSearchResult>)> onSuccess,
    std::function<void(std::string)> onError) {
    // Instant local Korean/popular company matches (merged with Yahoo live search)
    struct LocalEntry { const char* kr; const char* sym; const char* name; const char* exch; const char* type; };
    static const std::vector<LocalEntry> kLocalCatalog = {
        {"삼성전자",     "005930.KS", "Samsung Electronics (삼성전자)", "KRX",    "EQUITY"},
        {"SK하이닉스",   "000660.KS", "SK Hynix (SK하이닉스)",         "KRX",    "EQUITY"},
        {"현대차",       "005380.KS", "Hyundai Motor (현대차)",        "KRX",    "EQUITY"},
        {"네이버",       "035420.KS", "NAVER Corp (네이버)",           "KRX",    "EQUITY"},
        {"카카오",       "035720.KS", "Kakao Corp (카카오)",           "KRX",    "EQUITY"},
        {"LG에너지솔루션","373220.KS", "LG Energy Solution",           "KRX",    "EQUITY"},
        {"엔비디아",     "NVDA",      "NVIDIA Corporation (엔비디아)",  "NASDAQ", "EQUITY"},
        {"테슬라",       "TSLA",      "Tesla Inc (테슬라)",            "NASDAQ", "EQUITY"},
        {"애플",         "AAPL",      "Apple Inc (애플)",              "NASDAQ", "EQUITY"},
        {"마이크로소프트","MSFT",     "Microsoft Corp (마이크로소프트)", "NASDAQ", "EQUITY"},
        {"구글",         "GOOGL",     "Alphabet Inc (구글)",           "NASDAQ", "EQUITY"},
        {"아마존",       "AMZN",      "Amazon.com Inc (아마존)",       "NASDAQ", "EQUITY"},
        {"메타",         "META",      "Meta Platforms (메타)",         "NASDAQ", "EQUITY"},
        {"팔란티어",     "PLTR",      "Palantir Technologies (팔란티어)","NASDAQ","EQUITY"},
        {"비트코인",     "BTCUSDT",   "Bitcoin Spot (비트코인)",       "BINANCE","CRYPTO"},
        {"이더리움",     "ETHUSDT",   "Ethereum Spot (이더리움)",      "BINANCE","CRYPTO"},
        {"솔라나",       "SOLUSDT",   "Solana Spot (솔라나)",          "BINANCE","CRYPTO"}
    };

    const QString qLower = QString::fromStdString(query).trimmed().toLower();
    std::vector<ft::domain::SymbolSearchResult> localMatches;
    for (const auto& e : kLocalCatalog) {
        const QString kr = QString::fromUtf8(e.kr).toLower();
        const QString nm = QString::fromUtf8(e.name).toLower();
        const QString sm = QString::fromUtf8(e.sym).toLower();
        if (kr.contains(qLower) || nm.contains(qLower) || sm.contains(qLower)) {
            localMatches.push_back({e.sym, e.name, e.exch, e.type});
        }
    }

    QUrl url("https://query1.finance.yahoo.com/v1/finance/search");
    QUrlQuery uq;
    uq.addQueryItem("q", QString::fromStdString(query));
    uq.addQueryItem("quotesCount", "8");
    uq.addQueryItem("newsCount", "0");
    url.setQuery(uq);

    QNetworkReply* reply = m_nam->get(makeYahooRequest(url));
    connect(reply, &QNetworkReply::finished, this, [reply, localMatches, onSuccess, onError]() {
        reply->deleteLater();
        std::vector<ft::domain::SymbolSearchResult> merged = localMatches;

        if (reply->error() == QNetworkReply::NoError) {
            const QJsonArray quotes = QJsonDocument::fromJson(reply->readAll())
                                          .object().value("quotes").toArray();
            for (const auto& item : quotes) {
                const QJsonObject o = item.toObject();
                const std::string sym = o.value("symbol").toString().toStdString();
                if (sym.empty()) continue;

                bool dup = false;
                for (const auto& ex : merged) {
                    if (ex.symbol == sym) { dup = true; break; }
                }
                if (dup) continue;

                ft::domain::SymbolSearchResult r;
                r.symbol = sym;
                r.name = o.value("shortname").toString(
                             o.value("longname").toString(QString::fromStdString(sym))).toStdString();
                r.exchange = o.value("exchDisp").toString(o.value("exchange").toString()).toStdString();
                r.type = o.value("quoteType").toString().toStdString();
                merged.push_back(std::move(r));
                if (merged.size() >= 10) break;
            }
        } else if (merged.empty()) {
            onError("Symbol search error: " + reply->errorString().toStdString());
            return;
        }

        onSuccess(std::move(merged));
    });
}

} // namespace ft::data
