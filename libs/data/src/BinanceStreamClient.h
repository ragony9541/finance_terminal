#pragma once

#include "ft/domain/MarketModels.h"
#include <QObject>
#include <QString>
#include <string>

class QTimer;
class QWebSocket;

namespace ft::data {

// Read-only TLS WebSocket client for Binance public market streams.
// Security: wss:// only, never ignores SSL errors, strict JSON validation, exponential backoff.
class BinanceStreamClient : public QObject {
    Q_OBJECT
public:
    explicit BinanceStreamClient(QObject* parent = nullptr);
    ~BinanceStreamClient() override;

    void start();
    void stop();
    void setActiveCandleSymbol(const std::string& symbol);
    bool isConnected() const;

signals:
    void liveQuoteTick(ft::domain::Quote quote);
    void liveCandleTick(std::string symbol, ft::domain::Candle candle);
    void connectionStateChanged(bool connected);

private slots:
    void onConnected();
    void onDisconnected();
    void onTextMessageReceived(const QString& message);
    void onErrorOccurred();
    void scheduleReconnect();
    void openStream();

private:
    QWebSocket* m_socket = nullptr;
    QTimer* m_reconnectTimer = nullptr;
    std::string m_activeCandleSymbol = "BTCUSDT";
    bool m_running = false;
    int m_backoffMs = 2000;
};

} // namespace ft::data
