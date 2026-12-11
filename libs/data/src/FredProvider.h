#pragma once

#include "ft/domain/MarketModels.h"
#include <QObject>
#include <functional>
#include <string>
#include <vector>

class QNetworkAccessManager;

namespace ft::data {

class FredProvider : public QObject {
    Q_OBJECT
public:
    explicit FredProvider(QNetworkAccessManager* nam, QObject* parent = nullptr);

    void fetchMacroDashboard(std::function<void(std::vector<ft::domain::MacroIndicator>)> onSuccess,
                             std::function<void(std::string)> onError);

private:
    QNetworkAccessManager* m_nam = nullptr;
};

} // namespace ft::data
