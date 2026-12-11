#pragma once

#include "ft/domain/MarketModels.h"
#include <QObject>
#include <QString>
#include <set>
#include <string>
#include <vector>

class QTimer;
class QWebSocket;

namespace ft::data {

// Read-only TLS WebSocket client for Yahoo Finance live pricing stream (Protobuf over WSS).
// Zero external protobuf dependency; strict bounds-checked C++20 wire decoder.
class YahooStreamClient : public QObject {
    Q_OBJECT
public:
    explicit YahooStreamClient(QObject* parent = nullptr);
    ~YahooStreamClient() override;

    void start();
    void stop();
    void subscribeSymbols(const std::vector<std::string>& symbols);
    bool isConnected() const;

signals:
    void liveQuoteTick(ft::domain::Quote quote);
    void livePriceTick(std::string symbol, double price, std::int64_t timestampSec,
                       ft::domain::MarketSession session);
    void connectionStateChanged(bool connected);

private slots:
    void onConnected();
    void onDisconnected();
    void onTextMessageReceived(const QString& message);
    void onErrorOccurred();
    void openStream();

private:
    void sendSubscription();

    QWebSocket* m_socket = nullptr;
    QTimer* m_reconnectTimer = nullptr;
    std::set<std::string> m_symbols;
    bool m_running = false;
    int m_backoffMs = 2000;
};

} // namespace ft::data
