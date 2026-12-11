#include "FinancialJuiceProvider.h"
#include "ft/domain/Logger.h"

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QXmlStreamReader>

namespace ft::data {

namespace {

std::string formatRfc2822ToLocalTime(const QString& rawDate) {
    const QDateTime dt = QDateTime::fromString(rawDate.trimmed(), Qt::RFC2822Date);
    if (dt.isValid()) {
        return dt.toLocalTime().toString("MM-dd HH:mm").toStdString();
    }
    return rawDate.left(16).toStdString();
}

} // namespace

FinancialJuiceProvider::FinancialJuiceProvider(QNetworkAccessManager* nam, QObject* parent)
    : QObject(parent), m_nam(nam) {}

void FinancialJuiceProvider::fetchBreakingNews(
    std::function<void(std::vector<ft::domain::NewsItem>)> onSuccess,
    std::function<void(std::string)> onError) {
    QNetworkRequest req(QUrl("https://www.financialjuice.com/feed.ashx?xy=rss"));
    req.setHeader(QNetworkRequest::UserAgentHeader, "Mozilla/5.0 FinanceTerminal/0.1");
    req.setTransferTimeout(8000);

    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "FinancialJuice breaking RSS GET");

    QNetworkReply* reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [reply, onSuccess, onError]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            onError("FinancialJuice RSS error: " + reply->errorString().toStdString());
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
                    current.source = "FinancialJuice";
                    current.symbol = "FJ LIVE";
                } else if (inItem) {
                    if (tag == "title") {
                        QString title = xml.readElementText().trimmed();
                        if (title.startsWith("FinancialJuice: ")) {
                            title = title.mid(16);
                        }
                        current.title = title.toStdString();
                    } else if (tag == "link") {
                        current.url = xml.readElementText().trimmed().toStdString();
                    } else if (tag == "pubDate") {
                        current.publishedAt = formatRfc2822ToLocalTime(xml.readElementText());
                    }
                }
            } else if (xml.isEndElement() && xml.name().toString() == "item") {
                inItem = false;
                if (!current.title.empty()) {
                    items.push_back(std::move(current));
                }
                if (items.size() >= 40) break;
            }
        }

        onSuccess(std::move(items));
    });
}

} // namespace ft::data
