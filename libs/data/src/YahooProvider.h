#pragma once

#include "ft/domain/MarketModels.h"
#include <QObject>
#include <functional>
#include <string>
#include <vector>

class QNetworkAccessManager;

namespace ft::data {

class YahooProvider : public QObject {
    Q_OBJECT
public:
    explicit YahooProvider(QNetworkAccessManager* nam, QObject* parent = nullptr);

    void fetchChart(const std::string& symbol,
                    const std::string& range,
                    std::function<void(ft::domain::PriceSeries)> onSuccess,
                    std::function<void(std::string)> onError);

    void fetchDescription(const std::string& symbol,
                          std::function<void(ft::domain::SecurityDescription)> onSuccess,
                          std::function<void(std::string)> onError);

    void fetchOverviewQuotes(std::function<void(ft::domain::Quote)> onEachQuote,
                             std::function<void(std::string)> onError);

    void fetchNews(const std::string& symbol,
                   std::function<void(std::vector<ft::domain::NewsItem>)> onSuccess,
                   std::function<void(std::string)> onError);

    void searchSymbols(const std::string& query,
                       std::function<void(std::vector<ft::domain::SymbolSearchResult>)> onSuccess,
                       std::function<void(std::string)> onError);

private:
    QNetworkAccessManager* m_nam = nullptr;
};

} // namespace ft::data
