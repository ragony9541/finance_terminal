#include "YahooStreamClient.h"
#include "ft/domain/Command.h"
#include "ft/domain/Logger.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSslError>
#include <QTimer>
#include <QUrl>
#include <QWebSocket>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace ft::data {

namespace {

struct DecodedYahooTick {
    std::string symbol;
    double price = 0.0;
    std::int64_t timeMs = 0;
    std::string currency;
    double change = 0.0;
    double changePct = 0.0;
    int marketHours = 1; // 0=Pre, 1=Regular, 2=Post, 3=Extended
};

bool readVarint(const uint8_t* data, std::size_t size, std::size_t& pos, std::uint64_t& out) {
    out = 0;
    int shift = 0;
    while (pos < size && shift < 64) {
        const uint8_t b = data[pos++];
        out |= static_cast<std::uint64_t>(b & 0x7Fu) << shift;
        if ((b & 0x80u) == 0) return true;
        shift += 7;
    }
    return false;
}

bool readFloat32(const uint8_t* data, std::size_t size, std::size_t& pos, double& out) {
    if (pos + 4 > size) return false;
    float f = 0.0f;
    std::memcpy(&f, data + pos, 4);
    pos += 4;
    out = static_cast<double>(f);
    return true;
}

std::int64_t zigzagDecode(std::uint64_t n) {
    return static_cast<std::int64_t>((n >> 1) ^ (~(n & 1) + 1));
}

// Bounds-checked Protobuf wire decoder for Yahoo PricingData
bool decodeYahooPricingProto(const QByteArray& raw, DecodedYahooTick& out) {
    const auto* data = reinterpret_cast<const uint8_t*>(raw.constData());
    const std::size_t size = static_cast<std::size_t>(raw.size());
    std::size_t pos = 0;

    while (pos < size) {
        std::uint64_t key = 0;
        if (!readVarint(data, size, pos, key)) return false;
        const std::uint64_t fieldNum = key >> 3;
        const std::uint64_t wireType = key & 0x07u;

        if (wireType == 0) { // varint
            std::uint64_t v = 0;
            if (!readVarint(data, size, pos, v)) return false;
            if (fieldNum == 3) out.timeMs = zigzagDecode(v);
            else if (fieldNum == 7) out.marketHours = static_cast<int>(v);
        } else if (wireType == 1) { // 64-bit
            if (pos + 8 > size) return false;
            pos += 8;
        } else if (wireType == 2) { // length-delimited
            std::uint64_t len = 0;
            if (!readVarint(data, size, pos, len) || pos + len > size) return false;
            if (fieldNum == 1) {
                out.symbol.assign(reinterpret_cast<const char*>(data + pos), static_cast<std::size_t>(len));
            } else if (fieldNum == 4) {
                out.currency.assign(reinterpret_cast<const char*>(data + pos), static_cast<std::size_t>(len));
            }
            pos += static_cast<std::size_t>(len);
        } else if (wireType == 5) { // 32-bit float
            double f = 0.0;
            if (!readFloat32(data, size, pos, f)) return false;
            if (fieldNum == 2) out.price = f;
            else if (fieldNum == 8) out.changePct = f;
            else if (fieldNum == 12) out.change = f;
        } else {
            return false;
        }
    }

    return !out.symbol.empty() && std::isfinite(out.price) && out.price > 0.0;
}

ft::domain::MarketSession mapYahooMarketHours(int mh) {
    switch (mh) {
        case 0: return ft::domain::MarketSession::Pre;
        case 1: return ft::domain::MarketSession::Regular;
        case 2: return ft::domain::MarketSession::After;
        case 3: return ft::domain::MarketSession::Overnight;
        default: return ft::domain::MarketSession::Regular;
    }
}

} // namespace

YahooStreamClient::YahooStreamClient(QObject* parent)
    : QObject(parent),
      m_socket(new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this)),
      m_reconnectTimer(new QTimer(this)) {
    m_reconnectTimer->setSingleShot(true);

    // Default core equities & indices for instant live ticks
    m_symbols = {"NVDA", "TSLA", "AAPL", "MSFT", "^GSPC", "^IXIC", "^DJI", "KRW=X", "^TNX"};

    connect(m_socket, &QWebSocket::connected, this, &YahooStreamClient::onConnected);
    connect(m_socket, &QWebSocket::disconnected, this, &YahooStreamClient::onDisconnected);
    connect(m_socket, &QWebSocket::textMessageReceived, this, &YahooStreamClient::onTextMessageReceived);
    connect(m_socket, &QWebSocket::errorOccurred, this, &YahooStreamClient::onErrorOccurred);
    connect(m_socket, &QWebSocket::sslErrors, this, [](const QList<QSslError>& errors) {
        for (const auto& err : errors) {
            ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Error,
                                    "Yahoo WSS SSL error: " + err.errorString().toStdString());
        }
    });
    connect(m_reconnectTimer, &QTimer::timeout, this, &YahooStreamClient::openStream);
}

YahooStreamClient::~YahooStreamClient() {
    stop();
}

void YahooStreamClient::start() {
    if (m_running) return;
    m_running = true;
    m_backoffMs = 2000;
    openStream();
}

void YahooStreamClient::stop() {
    m_running = false;
    m_reconnectTimer->stop();
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->close();
    }
}

void YahooStreamClient::subscribeSymbols(const std::vector<std::string>& symbols) {
    bool changed = false;
    for (const auto& s : symbols) {
        if (s.empty()) continue;
        if (ft::domain::CommandParser::detectAssetClass(s) == ft::domain::AssetClass::Crypto) {
            continue; // Crypto uses Binance WSS
        }
        if (m_symbols.insert(s).second) {
            changed = true;
        }
    }
    if (changed && isConnected()) {
        sendSubscription();
    }
}

bool YahooStreamClient::isConnected() const {
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

void YahooStreamClient::openStream() {
    if (!m_running) return;
    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Connecting Yahoo Live WSS (streamer.finance.yahoo.com)");
    m_socket->open(QUrl("wss://streamer.finance.yahoo.com/?version=2"));
}

void YahooStreamClient::onConnected() {
    m_backoffMs = 2000;
    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Info,
                            "Yahoo Live WSS connected (" + std::to_string(m_symbols.size()) + " tickers)");
    emit connectionStateChanged(true);
    sendSubscription();
}

void YahooStreamClient::onDisconnected() {
    emit connectionStateChanged(false);
    if (m_running) {
        ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Warn,
                                "Yahoo WSS disconnected; reconnecting in " +
                                    std::to_string(m_backoffMs / 1000) + "s");
        m_reconnectTimer->start(m_backoffMs);
        m_backoffMs = std::min(30000, m_backoffMs * 2);
    }
}

void YahooStreamClient::onErrorOccurred() {
    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Error,
                            "Yahoo WSS error: " + m_socket->errorString().toStdString());
}

void YahooStreamClient::sendSubscription() {
    if (!isConnected() || m_symbols.empty()) return;
    QJsonArray arr;
    for (const auto& sym : m_symbols) {
        arr.append(QString::fromStdString(sym));
    }
    QJsonObject payload;
    payload["subscribe"] = arr;
    m_socket->sendTextMessage(QString::fromUtf8(QJsonDocument(payload).toJson(QJsonDocument::Compact)));
}

void YahooStreamClient::onTextMessageReceived(const QString& message) {
    if (message.size() > 32768) return;

    QByteArray base64Payload;
    if (message.startsWith('{')) {
        const QJsonObject obj = QJsonDocument::fromJson(message.toUtf8()).object();
        const QString b64 = obj.value("message").toString();
        if (b64.isEmpty()) return;
        base64Payload = b64.toUtf8();
    } else {
        base64Payload = message.toUtf8();
    }

    const QByteArray protoBytes = QByteArray::fromBase64(base64Payload);
    if (protoBytes.isEmpty()) return;

    DecodedYahooTick tick;
    if (!decodeYahooPricingProto(protoBytes, tick)) return;

    const auto session = mapYahooMarketHours(tick.marketHours);
    const std::int64_t tsSec = tick.timeMs > 1000000000000LL ? (tick.timeMs / 1000) : tick.timeMs;

    ft::domain::Quote q;
    q.symbol = tick.symbol;
    q.currency = tick.currency.empty() ? "USD" : tick.currency;
    q.price = tick.price;
    q.change = tick.change;
    q.changePct = tick.changePct;
    const auto ac = ft::domain::CommandParser::detectAssetClass(tick.symbol);
    q.region = (ac == ft::domain::AssetClass::EquityKR) ? "KR" : "US";

    emit liveQuoteTick(std::move(q));
    emit livePriceTick(tick.symbol, tick.price, tsSec, session);
}

} // namespace ft::data
