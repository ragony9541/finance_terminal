#pragma once

#include "ft/domain/MarketModels.h"
#include <QObject>
#include <functional>
#include <string>
#include <vector>

class QNetworkAccessManager;

namespace ft::data {

class FinancialJuiceProvider : public QObject {
    Q_OBJECT
public:
    explicit FinancialJuiceProvider(QNetworkAccessManager* nam, QObject* parent = nullptr);

    void fetchBreakingNews(std::function<void(std::vector<ft::domain::NewsItem>)> onSuccess,
                           std::function<void(std::string)> onError);

private:
    QNetworkAccessManager* m_nam = nullptr;
};

} // namespace ft::data
