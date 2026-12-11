#pragma once

#include "ft/domain/MarketModels.h"
#include <QObject>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

class QNetworkAccessManager;

namespace ft::data {

class SecEdgarProvider : public QObject {
    Q_OBJECT
public:
    explicit SecEdgarProvider(QNetworkAccessManager* nam, QObject* parent = nullptr);

    void fetchFilings(const std::string& symbol,
                      std::function<void(std::vector<ft::domain::FilingItem>)> onSuccess,
                      std::function<void(std::string)> onError);

private:
    void fetchSubmissionsForCik(const std::string& cik10,
                                std::function<void(std::vector<ft::domain::FilingItem>)> onSuccess,
                                std::function<void(std::string)> onError);

    QNetworkAccessManager* m_nam = nullptr;
    std::unordered_map<std::string, std::string> m_tickerToCik;
    bool m_cikMapLoaded = false;
};

} // namespace ft::data
