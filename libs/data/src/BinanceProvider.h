#pragma once

#include "ft/domain/MarketModels.h"
#include <QObject>
#include <functional>
#include <string>

class QNetworkAccessManager;

namespace ft::data {

class BinanceProvider : public QObject {
    Q_OBJECT
public:
    explicit BinanceProvider(QNetworkAccessManager* nam, QObject* parent = nullptr);

    void fetchKlines(const std::string& symbol,
                     int limit,
                     std::function<void(ft::domain::PriceSeries)> onSuccess,
                     std::function<void(std::string)> onError);

    void fetchCryptoOverview(std::function<void(ft::domain::Quote)> onEachQuote,
                             std::function<void(std::string)> onError);

    void fetchDescription(const std::string& symbol,
                          std::function<void(ft::domain::SecurityDescription)> onSuccess,
                          std::function<void(std::string)> onError);

private:
    QNetworkAccessManager* m_nam = nullptr;
};

} // namespace ft::data
