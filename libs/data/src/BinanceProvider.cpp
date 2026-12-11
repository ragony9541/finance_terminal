#include "BinanceProvider.h"
#include "ft/domain/Logger.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>

namespace ft::data {

namespace {

QNetworkRequest makeBinanceRequest(const QUrl& url) {
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "FinanceTerminal/0.1");
    req.setTransferTimeout(10000);
    return req;
}

} // namespace

BinanceProvider::BinanceProvider(QNetworkAccessManager* nam, QObject* parent)
    : QObject(parent), m_nam(nam) {}

void BinanceProvider::fetchKlines(const std::string& symbol,
                                  int limit,
                                  std::function<void(ft::domain::PriceSeries)> onSuccess,
                                  std::function<void(std::string)> onError) {
    QUrl url("https://api.binance.com/api/v3/klines");
    QUrlQuery q;
    q.addQueryItem("symbol", QString::fromStdString(symbol));
    q.addQueryItem("interval", "1d");
    q.addQueryItem("limit", QString::number(std::clamp(limit, 30, 1000)));
    url.setQuery(q);

    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Binance klines GET " + symbol);

    QNetworkReply* reply = m_nam->get(makeBinanceRequest(url));
    connect(reply, &QNetworkReply::finished, this, [reply, symbol, onSuccess, onError]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            onError("Binance klines error (" + symbol + "): " + reply->errorString().toStdString());
            return;
        }

        const QJsonArray arr = QJsonDocument::fromJson(reply->readAll()).array();
        if (arr.isEmpty()) {
            onError("Binance returned empty klines for " + symbol);
            return;
        }

        ft::domain::PriceSeries series;
        series.symbol = symbol;
        series.displayName = symbol + " (Binance Spot)";
        series.currency = "USDT";
        series.assetClass = ft::domain::AssetClass::Crypto;
        series.candles.reserve(arr.size());

        for (const auto& item : arr) {
            const QJsonArray row = item.toArray();
            if (row.size() < 6) continue;
            ft::domain::Candle c;
            c.timestampSec = static_cast<std::int64_t>(row[0].toDouble() / 1000.0);
            c.open = row[1].toString().toDouble();
            c.high = row[2].toString().toDouble();
            c.low = row[3].toString().toDouble();
            c.close = row[4].toString().toDouble();
            c.volume = row[5].toString().toDouble();
            series.candles.push_back(c);
        }

        onSuccess(std::move(series));
    });
}

void BinanceProvider::fetchCryptoOverview(std::function<void(ft::domain::Quote)> onEachQuote,
                                          std::function<void(std::string)> onError) {
    static const std::vector<std::pair<std::string, std::string>> kCoins = {
        {"BTCUSDT", "Bitcoin"},
        {"ETHUSDT", "Ethereum"},
        {"SOLUSDT", "Solana"},
        {"XRPUSDT", "XRP"}
    };

    for (const auto& [sym, name] : kCoins) {
        QUrl url("https://api.binance.com/api/v3/ticker/24hr");
        QUrlQuery q;
        q.addQueryItem("symbol", QString::fromStdString(sym));
        url.setQuery(q);

        QNetworkReply* reply = m_nam->get(makeBinanceRequest(url));
        connect(reply, &QNetworkReply::finished, this, [reply, sym, name, onEachQuote, onError]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                onError("Binance ticker error (" + sym + "): " + reply->errorString().toStdString());
                return;
            }
            const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
            ft::domain::Quote qt;
            qt.symbol = sym;
            qt.name = name;
            qt.region = "CRYPTO";
            qt.currency = "USDT";
            qt.price = obj.value("lastPrice").toString().toDouble();
            qt.change = obj.value("priceChange").toString().toDouble();
            qt.changePct = obj.value("priceChangePercent").toString().toDouble();
            onEachQuote(std::move(qt));
        });
    }
}

void BinanceProvider::fetchDescription(const std::string& symbol,
                                       std::function<void(ft::domain::SecurityDescription)> onSuccess,
                                       std::function<void(std::string)> onError) {
    QUrl url("https://api.binance.com/api/v3/ticker/24hr");
    QUrlQuery q;
    q.addQueryItem("symbol", QString::fromStdString(symbol));
    url.setQuery(q);

    QNetworkReply* reply = m_nam->get(makeBinanceRequest(url));
    connect(reply, &QNetworkReply::finished, this, [reply, symbol, onSuccess, onError]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            onError("Binance DES error (" + symbol + "): " + reply->errorString().toStdString());
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        ft::domain::SecurityDescription desc;
        desc.symbol = symbol;
        desc.name = symbol + " Spot Pair";
        desc.exchange = "BINANCE";
        desc.sector = "CRYPTOCURRENCY";
        desc.currency = "USDT";
        desc.price = obj.value("lastPrice").toString().toDouble();
        desc.changePct = obj.value("priceChangePercent").toString().toDouble();
        desc.week52High = obj.value("highPrice").toString().toDouble();
        desc.week52Low = obj.value("lowPrice").toString().toDouble();
        desc.volume = obj.value("quoteVolume").toString().toDouble();
        desc.summary = "24h High/Low shown in 52W fields. Quote Volume (USDT): " +
                       obj.value("quoteVolume").toString().toStdString() +
                       "\nData Source: Binance Public REST API (No API key required).";
        onSuccess(std::move(desc));
    });
}

} // namespace ft::data
