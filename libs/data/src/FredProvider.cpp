#include "FredProvider.h"
#include "ft/domain/Logger.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>
#include <memory>

namespace ft::data {

namespace {

struct MacroSpec {
    const char* id;
    const char* name;
    const char* unit;
};

const std::vector<MacroSpec> kFredSeries = {
    {"FEDFUNDS", "US Fed Funds Rate",     "%"},
    {"DGS10",    "US 10Y Treasury Yield", "%"},
    {"T10Y2Y",   "10Y-2Y Yield Spread",   "%"},
    {"CPIAUCSL", "US CPI Index",          "Idx"},
    {"UNRATE",   "US Unemployment Rate",  "%"}
};

const std::vector<MacroSpec> kYahooMacroFallback = {
    {"^TNX",     "US 10Y Treasury Yield (Yahoo)", "%"},
    {"^FVX",     "US 5Y Treasury Yield (Yahoo)",  "%"},
    {"^IRX",     "US 13W T-Bill Yield (Yahoo)",   "%"},
    {"^VIX",     "CBOE VIX Volatility",           "pts"},
    {"DX-Y.NYB", "US Dollar Index (DXY)",         "pts"},
    {"KRW=X",    "USD / KRW Exchange Rate",       "KRW"}
};

} // namespace

FredProvider::FredProvider(QNetworkAccessManager* nam, QObject* parent)
    : QObject(parent), m_nam(nam) {}

void FredProvider::fetchMacroDashboard(
    std::function<void(std::vector<ft::domain::MacroIndicator>)> onSuccess,
    std::function<void(std::string)> onError) {
    const QString fredKey = qEnvironmentVariable("FRED_API_KEY");
    const bool useFred = !fredKey.isEmpty();

    auto results = std::make_shared<std::vector<ft::domain::MacroIndicator>>();
    auto remaining = std::make_shared<int>(
        static_cast<int>(useFred ? kFredSeries.size() : kYahooMacroFallback.size()));

    if (useFred) {
        ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                                "Fetching ECO macro indicators from FRED API");
        for (const auto& spec : kFredSeries) {
            QUrl url("https://api.stlouisfed.org/fred/series/observations");
            QUrlQuery q;
            q.addQueryItem("series_id", spec.id);
            q.addQueryItem("api_key", fredKey);
            q.addQueryItem("file_type", "json");
            q.addQueryItem("sort_order", "desc");
            q.addQueryItem("limit", "5");
            url.setQuery(q);

            QNetworkRequest req(url);
            req.setTransferTimeout(10000);
            QNetworkReply* reply = m_nam->get(req);
            connect(reply, &QNetworkReply::finished, this,
                    [reply, spec, results, remaining, onSuccess, onError]() {
                        reply->deleteLater();
                        if (reply->error() == QNetworkReply::NoError) {
                            const QJsonArray obs =
                                QJsonDocument::fromJson(reply->readAll()).object().value("observations").toArray();
                            ft::domain::MacroIndicator ind;
                            ind.id = spec.id;
                            ind.name = spec.name;
                            ind.unit = spec.unit;
                            ind.source = "FRED";
                            int found = 0;
                            for (const auto& item : obs) {
                                const QJsonObject o = item.toObject();
                                const QString valStr = o.value("value").toString();
                                bool ok = false;
                                const double val = valStr.toDouble(&ok);
                                if (!ok) continue;
                                if (found == 0) {
                                    ind.latestValue = val;
                                    ind.latestDate = o.value("date").toString().toStdString();
                                    ++found;
                                } else if (found == 1) {
                                    ind.previousValue = val;
                                    ++found;
                                    break;
                                }
                            }
                            if (found > 0) results->push_back(std::move(ind));
                        } else {
                            onError(std::string("FRED error (") + spec.id + "): " +
                                    reply->errorString().toStdString());
                        }
                        if (--(*remaining) == 0) {
                            onSuccess(*results);
                        }
                    });
        }
        return;
    }

    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "FRED_API_KEY not set; using live Yahoo macro rates/FX fallback");
    for (const auto& spec : kYahooMacroFallback) {
        QUrl url(QString("https://query1.finance.yahoo.com/v8/finance/chart/%1").arg(spec.id));
        QUrlQuery q;
        q.addQueryItem("range", "5d");
        q.addQueryItem("interval", "1d");
        url.setQuery(q);

        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader,
                      "Mozilla/5.0 (Windows NT 10.0; ARM64) FinanceTerminal/0.1");
        req.setTransferTimeout(10000);
        QNetworkReply* reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this,
                [reply, spec, results, remaining, onSuccess]() {
                    reply->deleteLater();
                    if (reply->error() == QNetworkReply::NoError) {
                        const QJsonArray res = QJsonDocument::fromJson(reply->readAll())
                                                   .object().value("chart").toObject().value("result").toArray();
                        if (!res.isEmpty()) {
                            const QJsonObject meta = res.first().toObject().value("meta").toObject();
                            ft::domain::MacroIndicator ind;
                            ind.id = spec.id;
                            ind.name = spec.name;
                            ind.unit = spec.unit;
                            ind.latestValue = meta.value("regularMarketPrice").toDouble();
                            ind.previousValue = meta.value("chartPreviousClose").toDouble(ind.latestValue);
                            ind.latestDate = "LIVE";
                            ind.source = "Yahoo (Set FRED_API_KEY for FRED)";
                            results->push_back(std::move(ind));
                        }
                    }
                    if (--(*remaining) == 0) {
                        onSuccess(*results);
                    }
                });
    }
}

} // namespace ft::data
