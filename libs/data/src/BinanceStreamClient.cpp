#include "BinanceStreamClient.h"
#include "ft/domain/Logger.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSslError>
#include <QTimer>
#include <QUrl>
#include <QWebSocket>
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace ft::data {

namespace {

bool isValidPrice(double v) {
    return std::isfinite(v) && v > 0.0;
}

std::string friendlyCryptoName(const std::string& symbol) {
    static const std::unordered_map<std::string, std::string> kNames = {
        {"BTCUSDT", "Bitcoin"},
        {"ETHUSDT", "Ethereum"},
        {"SOLUSDT", "Solana"},
        {"XRPUSDT", "XRP"}
    };
    auto it = kNames.find(symbol);
    return it != kNames.end() ? it->second : symbol;
}

} // namespace

BinanceStreamClient::BinanceStreamClient(QObject* parent)
    : QObject(parent),
      m_socket(new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this)),
      m_reconnectTimer(new QTimer(this)) {
    m_reconnectTimer->setSingleShot(true);

    connect(m_socket, &QWebSocket::connected, this, &BinanceStreamClient::onConnected);
    connect(m_socket, &QWebSocket::disconnected, this, &BinanceStreamClient::onDisconnected);
    connect(m_socket, &QWebSocket::textMessageReceived, this, &BinanceStreamClient::onTextMessageReceived);
    connect(m_socket, &QWebSocket::errorOccurred, this, &BinanceStreamClient::onErrorOccurred);
    connect(m_socket, &QWebSocket::sslErrors, this, [](const QList<QSslError>& errors) {
        // Strictly enforce TLS verification — never call ignoreSslErrors()
        for (const auto& err : errors) {
            ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Error,
                                    "Binance WSS SSL error: " + err.errorString().toStdString());
        }
    });
    connect(m_reconnectTimer, &QTimer::timeout, this, &BinanceStreamClient::openStream);
}

BinanceStreamClient::~BinanceStreamClient() {
    stop();
}

void BinanceStreamClient::start() {
    if (m_running) return;
    m_running = true;
    m_backoffMs = 2000;
    openStream();
}

void BinanceStreamClient::stop() {
    m_running = false;
    m_reconnectTimer->stop();
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->close();
    }
}

void BinanceStreamClient::setActiveCandleSymbol(const std::string& symbol) {
    if (symbol.empty() || symbol == m_activeCandleSymbol) return;
    m_activeCandleSymbol = symbol;
    if (m_running) {
        m_socket->close();
        m_backoffMs = 500;
        m_reconnectTimer->start(200);
    }
}

bool BinanceStreamClient::isConnected() const {
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

void BinanceStreamClient::openStream() {
    if (!m_running) return;

    QString activeLower = QString::fromStdString(m_activeCandleSymbol).toLower();
    // Combined read-only public TLS stream (4 major crypto miniTickers + active 1d live candle)
    const QString streams = QString(
        "btcusdt@miniTicker/ethusdt@miniTicker/solusdt@miniTicker/xrpusdt@miniTicker/%1@kline_1d")
        .arg(activeLower);
    const QUrl url("wss://stream.binance.com:9443/stream?streams=" + streams);

    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Connecting Binance WSS (" + m_activeCandleSymbol + " live)");
    m_socket->open(url);
}

void BinanceStreamClient::onConnected() {
    m_backoffMs = 2000;
    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Binance WSS connected (TLS encrypted, read-only)");
    emit connectionStateChanged(true);
}

void BinanceStreamClient::onDisconnected() {
    emit connectionStateChanged(false);
    if (m_running) {
        ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Warn,
                                "Binance WSS disconnected; reconnecting in " +
                                    std::to_string(m_backoffMs / 1000) + "s");
        scheduleReconnect();
    }
}

void BinanceStreamClient::onErrorOccurred() {
    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Error,
                            "Binance WSS error: " + m_socket->errorString().toStdString());
}

void BinanceStreamClient::scheduleReconnect() {
    if (!m_running) return;
    m_reconnectTimer->start(m_backoffMs);
    m_backoffMs = std::min(30000, m_backoffMs * 2);
}

void BinanceStreamClient::onTextMessageReceived(const QString& message) {
    // Guard against oversized payloads
    if (message.size() > 65536) return;

    const QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
    if (!doc.isObject()) return;

    const QJsonObject root = doc.object();
    const QJsonObject data = root.value("data").toObject();
    const QString eventType = data.value("e").toString();

    if (eventType == "24hrMiniTicker") {
        const std::string sym = data.value("s").toString().toUpper().toStdString();
        const double closeP = data.value("c").toString().toDouble();
        const double openP = data.value("o").toString().toDouble();
        if (sym.empty() || !isValidPrice(closeP) || !isValidPrice(openP)) return;

        ft::domain::Quote q;
        q.symbol = sym;
        q.name = friendlyCryptoName(sym);
        q.region = "CRYPTO";
        q.currency = "USDT";
        q.price = closeP;
        q.change = closeP - openP;
        q.changePct = ((closeP - openP) / openP) * 100.0;
        emit liveQuoteTick(std::move(q));
        return;
    }

    if (eventType == "kline") {
        const std::string sym = data.value("s").toString().toUpper().toStdString();
        const QJsonObject k = data.value("k").toObject();
        ft::domain::Candle c;
        c.timestampSec = static_cast<std::int64_t>(k.value("t").toDouble() / 1000.0);
        c.open = k.value("o").toString().toDouble();
        c.high = k.value("h").toString().toDouble();
        c.low = k.value("l").toString().toDouble();
        c.close = k.value("c").toString().toDouble();
        c.volume = k.value("v").toString().toDouble();
        if (sym.empty() || !isValidPrice(c.close) || !isValidPrice(c.open)) return;

        emit liveCandleTick(sym, c);
    }
}

} // namespace ft::data
