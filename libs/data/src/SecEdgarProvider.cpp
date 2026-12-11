#include "SecEdgarProvider.h"
#include "ft/domain/Logger.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace ft::data {

namespace {

QNetworkRequest makeSecRequest(const QUrl& url) {
    QNetworkRequest req(url);
    // SEC EDGAR requires a descriptive User-Agent header
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  "FinanceTerminal/0.1 (contact: desktop-research@example.com)");
    req.setTransferTimeout(12000);
    return req;
}

std::string padCik10(const std::string& raw) {
    if (raw.size() >= 10) return raw;
    return std::string(10 - raw.size(), '0') + raw;
}

} // namespace

SecEdgarProvider::SecEdgarProvider(QNetworkAccessManager* nam, QObject* parent)
    : QObject(parent), m_nam(nam) {}

void SecEdgarProvider::fetchFilings(const std::string& symbol,
                                    std::function<void(std::vector<ft::domain::FilingItem>)> onSuccess,
                                    std::function<void(std::string)> onError) {
    if (m_cikMapLoaded) {
        auto it = m_tickerToCik.find(symbol);
        if (it == m_tickerToCik.end()) {
            onError("Ticker '" + symbol + "' not found in SEC EDGAR (US equities only).");
            return;
        }
        fetchSubmissionsForCik(it->second, std::move(onSuccess), std::move(onError));
        return;
    }

    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Loading SEC EDGAR ticker->CIK index");

    QUrl url("https://www.sec.gov/files/company_tickers.json");
    QNetworkReply* reply = m_nam->get(makeSecRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, symbol, onSuccess, onError]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            onError("SEC EDGAR ticker index error: " + reply->errorString().toStdString());
            return;
        }

        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        for (auto it = root.begin(); it != root.end(); ++it) {
            const QJsonObject entry = it.value().toObject();
            const std::string ticker = entry.value("ticker").toString().toUpper().toStdString();
            const std::string cik = std::to_string(static_cast<long long>(entry.value("cik_str").toDouble()));
            if (!ticker.empty()) {
                m_tickerToCik[ticker] = padCik10(cik);
            }
        }
        m_cikMapLoaded = true;

        auto found = m_tickerToCik.find(symbol);
        if (found == m_tickerToCik.end()) {
            onError("Ticker '" + symbol + "' not found in SEC EDGAR (US equities only).");
            return;
        }
        fetchSubmissionsForCik(found->second, onSuccess, onError);
    });
}

void SecEdgarProvider::fetchSubmissionsForCik(
    const std::string& cik10,
    std::function<void(std::vector<ft::domain::FilingItem>)> onSuccess,
    std::function<void(std::string)> onError) {
    QUrl url(QString("https://data.sec.gov/submissions/CIK%1.json")
                 .arg(QString::fromStdString(cik10)));

    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "SEC EDGAR submissions GET CIK" + cik10);

    QNetworkReply* reply = m_nam->get(makeSecRequest(url));
    connect(reply, &QNetworkReply::finished, this, [reply, cik10, onSuccess, onError]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            onError("SEC EDGAR submissions error: " + reply->errorString().toStdString());
            return;
        }

        const QJsonObject recent = QJsonDocument::fromJson(reply->readAll())
                                       .object().value("filings").toObject().value("recent").toObject();
        const QJsonArray forms = recent.value("form").toArray();
        const QJsonArray filingDates = recent.value("filingDate").toArray();
        const QJsonArray reportDates = recent.value("reportDate").toArray();
        const QJsonArray accNums = recent.value("accessionNumber").toArray();
        const QJsonArray docs = recent.value("primaryDocument").toArray();

        const long long cikNoZero = std::stoll(cik10);
        std::vector<ft::domain::FilingItem> items;

        for (int i = 0; i < forms.size() && items.size() < 25; ++i) {
            const std::string form = forms[i].toString().toStdString();
            if (form != "10-K" && form != "10-Q" && form != "8-K" && form != "20-F") {
                continue;
            }
            ft::domain::FilingItem item;
            item.form = form;
            item.filingDate = filingDates[i].toString().toStdString();
            item.reportDate = reportDates[i].toString().toStdString();
            item.accessionNumber = accNums[i].toString().toStdString();
            item.primaryDocument = docs[i].toString().toStdString();

            QString accCompact = QString::fromStdString(item.accessionNumber);
            accCompact.remove('-');
            item.url = "https://www.sec.gov/Archives/edgar/data/" +
                       std::to_string(cikNoZero) + "/" +
                       accCompact.toStdString() + "/" + item.primaryDocument;
            items.push_back(std::move(item));
        }

        onSuccess(std::move(items));
    });
}

} // namespace ft::data
