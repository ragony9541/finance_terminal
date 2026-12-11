#include "ft/ui/ChartWidget.h"
#include "ft/ui/Theme.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPolygon>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>

namespace ft::ui {

namespace {

QColor scoreColor(int score) {
    if (score >= 20) return ThemeColors::Green;
    if (score <= -20) return ThemeColors::Red;
    return ThemeColors::Amber;
}

QString sessionLabelKr(ft::domain::MarketSession s) {
    switch (s) {
        case ft::domain::MarketSession::Pre:       return "프리장";
        case ft::domain::MarketSession::Regular:   return "본장";
        case ft::domain::MarketSession::After:     return "애프터";
        case ft::domain::MarketSession::Overnight: return "오버나잇";
    }
    return "본장";
}

QColor sessionBandColor(ft::domain::MarketSession s) {
    switch (s) {
        case ft::domain::MarketSession::Pre:       return QColor(255, 175, 0, 22);
        case ft::domain::MarketSession::After:     return QColor(99, 102, 241, 28);
        case ft::domain::MarketSession::Overnight: return QColor(6, 182, 212, 24);
        case ft::domain::MarketSession::Regular:   return QColor(0, 0, 0, 0);
    }
    return QColor(0, 0, 0, 0);
}

} // namespace

ScoreMixRibbon::ScoreMixRibbon(QWidget* parent) : QWidget(parent) {
    setFixedHeight(58);
}

void ScoreMixRibbon::setScoreSummary(const ft::domain::TechnicalScoreSummary& summary) {
    m_summary = summary;
    update();
}

void ScoreMixRibbon::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor("#080B10"));

    p.setPen(QColor("#242A35"));
    p.drawRect(rect().adjusted(0, 0, -1, -1));

    if (m_summary.components.empty()) {
        p.setPen(ThemeColors::TextMuted);
        p.drawText(rect().adjusted(10, 0, -10, 0), Qt::AlignVCenter, "SCORE MIX — Waiting for price series...");
        return;
    }

    // Left block: Overall SCORE MIX meter (-100 .. +100)
    const int leftW = std::min(290, width() / 3);
    const QRect leftRect(6, 4, leftW - 10, height() - 8);
    const QColor mainCol = scoreColor(m_summary.overallScore);

    p.setPen(ThemeColors::Amber);
    QFont boldFont = font();
    boldFont.setBold(true);
    p.setFont(boldFont);
    p.drawText(leftRect.left(), leftRect.top() + 13, "SCORE MIX");

    p.setPen(mainCol);
    const QString scoreText = QString("%1%2  %3")
                                  .arg(m_summary.overallScore > 0 ? "+" : "")
                                  .arg(m_summary.overallScore)
                                  .arg(QString::fromStdString(m_summary.verdict));
    p.drawText(leftRect.left() + 76, leftRect.top() + 13, scoreText);

    // Center-zero bipolar gauge bar
    const QRect barRect(leftRect.left(), leftRect.top() + 24, leftRect.width(), 14);
    p.fillRect(barRect, QColor("#141922"));
    p.setPen(QColor("#2A3140"));
    p.drawRect(barRect);

    const int midX = barRect.center().x();
    const double frac = std::clamp(static_cast<double>(m_summary.overallScore) / 100.0, -1.0, 1.0);
    const int fillW = static_cast<int>(std::abs(frac) * (barRect.width() / 2.0));
    if (frac >= 0.0) {
        p.fillRect(QRect(midX, barRect.top() + 2, fillW, barRect.height() - 3), mainCol);
    } else {
        p.fillRect(QRect(midX - fillW, barRect.top() + 2, fillW, barRect.height() - 3), mainCol);
    }
    p.setPen(ThemeColors::TextPrimary);
    p.drawLine(midX, barRect.top(), midX, barRect.bottom());

    // Right block: 5 indicator visual cards
    const int n = static_cast<int>(m_summary.components.size());
    const int cardsLeft = leftW + 4;
    const int availW = width() - cardsLeft - 6;
    if (availW < 120 || n <= 0) return;

    const int gap = 6;
    const int cardW = std::max(60, (availW - gap * (n - 1)) / n);

    for (int i = 0; i < n; ++i) {
        const auto& c = m_summary.components[i];
        const QRect card(cardsLeft + i * (cardW + gap), 5, cardW, height() - 10);
        const QColor col = scoreColor(c.score);

        p.fillRect(card, QColor("#0E121A"));
        p.setPen(QColor("#232A36"));
        p.drawRect(card);

        // Top accent bar
        p.fillRect(QRect(card.left() + 1, card.top() + 1, card.width() - 1, 3), col);

        p.setFont(boldFont);
        p.setPen(ThemeColors::TextMuted);
        p.drawText(card.adjusted(6, 6, -4, 0), Qt::AlignLeft | Qt::AlignTop,
                   QString::fromStdString(c.name));

        p.setPen(col);
        p.drawText(card.adjusted(4, 6, -6, 0), Qt::AlignRight | Qt::AlignTop,
                   QString("%1%2").arg(c.score > 0 ? "+" : "").arg(c.score));

        QFont normalFont = font();
        normalFont.setPointSize(9);
        p.setFont(normalFont);
        p.setPen(ThemeColors::TextPrimary);
        p.drawText(card.adjusted(6, 24, -4, -3), Qt::AlignLeft | Qt::AlignVCenter,
                   QString::fromStdString(c.detail));
    }
}

CandlestickCanvas::CandlestickCanvas(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setMinimumHeight(260);
    m_mas = {
        {20,  QColor("#FACC15"), false, {}},
        {50,  ThemeColors::Cyan, true,  {}},
        {60,  QColor("#34D399"), false, {}},
        {100, QColor("#F472B6"), true,  {}},
        {120, QColor("#A78BFA"), true,  {}},
        {200, ThemeColors::Amber, true, {}},
        {300, QColor("#E2E8F0"), true,  {}}
    };
}

void CandlestickCanvas::setMaEnabled(int period, bool on) {
    for (auto& ma : m_mas) {
        if (ma.period == period) {
            ma.enabled = on;
            break;
        }
    }
    update();
}

void CandlestickCanvas::setPriceSeries(const ft::domain::PriceSeries& series) {
    m_series = series;
    m_rightOffset = 0;
    m_visibleCount = std::clamp<int>(static_cast<int>(m_series.candles.size()), 30, 150);
    recomputeIndicators();
    update();
}

void CandlestickCanvas::updateLastCandle(const ft::domain::Candle& candle) {
    if (m_series.candles.empty()) return;
    auto& back = m_series.candles.back();
    if (candle.timestampSec >= back.timestampSec &&
        (candle.timestampSec - back.timestampSec) < 86400) {
        back = candle;
    } else if (candle.timestampSec > back.timestampSec) {
        m_series.candles.push_back(candle);
    }
    recomputeIndicators();
    update();
}

void CandlestickCanvas::applyLiveTick(double price, std::int64_t timestampSec,
                                      ft::domain::MarketSession session) {
    if (m_series.candles.empty() || price <= 0.0) return;
    auto& back = m_series.candles.back();
    back.close = price;
    back.high = std::max(back.high, price);
    back.low = std::min(back.low, price);
    if (timestampSec > 0) back.timestampSec = std::max(back.timestampSec, timestampSec);
    if (m_series.isIntraday) back.session = session;

    m_series.activeSession = session;
    if (session == ft::domain::MarketSession::Regular) {
        m_series.regularMarketPrice = price;
    } else {
        m_series.extendedPrice = price;
    }
    recomputeIndicators();
    update();
}

double CandlestickCanvas::previousClose() const {
    if (m_series.candles.size() >= 2) {
        return m_series.candles[m_series.candles.size() - 2].close;
    }
    if (!m_series.candles.empty()) {
        return m_series.candles.back().open;
    }
    return 0.0;
}

void CandlestickCanvas::recomputeIndicators() {
    using ft::domain::Indicators;
    for (auto& ma : m_mas) {
        ma.values = Indicators::sma(m_series.candles, ma.period);
    }
    m_sma50 = Indicators::sma(m_series.candles, 50);
    m_sma200 = Indicators::sma(m_series.candles, 200);
    m_bb = Indicators::bollinger(m_series.candles, 20, 2.0);
    m_rsi14 = Indicators::rsi(m_series.candles, 14);
    m_macd = Indicators::macd(m_series.candles, 12, 26, 9);
    m_signals = Indicators::detectSignals(m_series.candles, m_sma50, m_sma200, m_rsi14);
    m_scoreSummary = Indicators::evaluateScoreMix(
        m_series.candles, m_sma50, m_sma200, m_bb, m_rsi14, m_macd);
    emit scoreSummaryUpdated(m_scoreSummary);
}

void CandlestickCanvas::wheelEvent(QWheelEvent* event) {
    if (m_series.candles.empty()) return;
    const int delta = event->angleDelta().y();
    if (delta > 0) m_visibleCount = std::max(20, static_cast<int>(m_visibleCount * 0.85));
    else if (delta < 0) m_visibleCount = std::min(static_cast<int>(m_series.candles.size()),
                                                  static_cast<int>(m_visibleCount * 1.18) + 5);
    update();
}

void CandlestickCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_lastDragPos = event->pos();
    }
}

void CandlestickCanvas::mouseMoveEvent(QMouseEvent* event) {
    m_mousePos = event->pos();
    m_mouseInside = true;
    if (m_dragging && !m_series.candles.empty()) {
        const int dx = event->pos().x() - m_lastDragPos.x();
        const double pxPerBar = std::max(1.0, static_cast<double>(width() - 88) / m_visibleCount);
        const int barShift = static_cast<int>(dx / pxPerBar);
        if (barShift != 0) {
            const int maxOffset = std::max(0, static_cast<int>(m_series.candles.size()) - m_visibleCount);
            m_rightOffset = std::clamp(m_rightOffset + barShift, 0, maxOffset);
            m_lastDragPos = event->pos();
        }
    }
    update();
}

void CandlestickCanvas::mouseReleaseEvent(QMouseEvent*) { m_dragging = false; }
void CandlestickCanvas::leaveEvent(QEvent*) { m_mouseInside = false; update(); }

void CandlestickCanvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(rect(), ThemeColors::Background);

    const int n = static_cast<int>(m_series.candles.size());
    if (n == 0) {
        p.setPen(ThemeColors::Amber);
        p.drawText(rect(), Qt::AlignCenter, "Type '<TICKER> GP' (e.g. NVDA GP, 삼성전자 GP, BTC GP) to load chart");
        return;
    }

    // Dynamic vertical layout: Price + Volume + optional RSI + optional MACD
    const int leftMargin = 10;
    const int rightAxisW = 74;
    const int chartW = width() - leftMargin - rightAxisW;
    const int topY0 = 24;
    const int bottomPad = 18;
    const int totalH = height() - topY0 - bottomPad;

    const int subPanels = (m_showRsi ? 1 : 0) + (m_showMacd ? 1 : 0);
    const int subH = subPanels > 0 ? std::min(88, totalH / (subPanels + 3)) : 0;
    const int volH = std::max(34, static_cast<int>(totalH * 0.12));
    const int gap = 6;
    const int priceH = std::max(100, totalH - volH - subPanels * (subH + gap) - gap);

    const QRect priceRect(leftMargin, topY0, chartW, priceH);
    const QRect volRect(leftMargin, priceRect.bottom() + gap, chartW, volH);
    int nextTop = volRect.bottom() + gap;
    QRect rsiRect, macdRect;
    if (m_showRsi) {
        rsiRect = QRect(leftMargin, nextTop, chartW, subH);
        nextTop = rsiRect.bottom() + gap;
    }
    if (m_showMacd) {
        macdRect = QRect(leftMargin, nextTop, chartW, subH);
    }

    const int endIdx = std::clamp(n - m_rightOffset, 1, n);
    const int startIdx = std::max(0, endIdx - m_visibleCount);
    const int count = endIdx - startIdx;
    if (count <= 0) return;

    double minPrice = std::numeric_limits<double>::max();
    double maxPrice = std::numeric_limits<double>::lowest();
    double maxVol = 1.0;

    for (int i = startIdx; i < endIdx; ++i) {
        const auto& c = m_series.candles[i];
        minPrice = std::min(minPrice, c.low);
        maxPrice = std::max(maxPrice, c.high);
        if (m_showSma) {
            for (const auto& ma : m_mas) {
                if (ma.enabled && i < static_cast<int>(ma.values.size()) && !std::isnan(ma.values[i])) {
                    minPrice = std::min(minPrice, ma.values[i]);
                    maxPrice = std::max(maxPrice, ma.values[i]);
                }
            }
        }
        if (m_showBb) {
            if (!std::isnan(m_bb.lower[i])) minPrice = std::min(minPrice, m_bb.lower[i]);
            if (!std::isnan(m_bb.upper[i])) maxPrice = std::max(maxPrice, m_bb.upper[i]);
        }
        maxVol = std::max(maxVol, c.volume);
    }

    const double pad = (maxPrice - minPrice) * 0.06;
    minPrice -= pad;
    maxPrice += pad;
    if (maxPrice <= minPrice) maxPrice = minPrice + 1.0;

    auto priceToY = [&](double price) {
        const double ratio = (price - minPrice) / (maxPrice - minPrice);
        return priceRect.bottom() - static_cast<int>(ratio * priceRect.height());
    };
    const double stepX = static_cast<double>(priceRect.width()) / static_cast<double>(count);
    auto idxToX = [&](int i) {
        return priceRect.left() + static_cast<int>((i - startIdx + 0.5) * stepX);
    };

    // Grid & Price Y-Axis
    p.setPen(ThemeColors::GridLine);
    p.drawRect(priceRect);
    p.drawRect(volRect);

    // Intraday session background bands (프리장 / 본장 / 애프터 / 오버나잇)
    if (m_series.isIntraday) {
        int segStart = startIdx;
        while (segStart < endIdx) {
            const auto sess = m_series.candles[segStart].session;
            int segEnd = segStart + 1;
            while (segEnd < endIdx && m_series.candles[segEnd].session == sess) {
                ++segEnd;
            }
            const int x1 = idxToX(segStart) - static_cast<int>(stepX * 0.5);
            const int x2 = idxToX(segEnd - 1) + static_cast<int>(stepX * 0.5);
            const int leftX = std::max(priceRect.left() + 1, x1);
            const int rightX = std::min(priceRect.right() - 1, x2);
            const int w = rightX - leftX;
            if (w > 2) {
                const QColor bandCol = sessionBandColor(sess);
                if (bandCol.alpha() > 0) {
                    p.fillRect(QRect(leftX, priceRect.top() + 1, w, priceRect.height() - 1), bandCol);
                }
                if (w >= 44) {
                    p.setPen(sess == ft::domain::MarketSession::Regular ? QColor("#556070")
                                                                        : ThemeColors::Amber);
                    p.drawText(leftX + 4, priceRect.top() + 13, sessionLabelKr(sess));
                }
            }
            segStart = segEnd;
        }
    }
    for (int g = 0; g <= 4; ++g) {
        const double val = minPrice + (maxPrice - minPrice) * (static_cast<double>(g) / 4.0);
        const int y = priceToY(val);
        p.setPen(ThemeColors::GridLine);
        p.drawLine(priceRect.left(), y, priceRect.right(), y);
        p.setPen(ThemeColors::TextMuted);
        p.drawText(priceRect.right() + 6, y + 4, QString::number(val, 'f', val >= 1000.0 ? 0 : 2));
    }

    // Bollinger Bands translucent neon channel
    if (m_showBb) {
        QPolygon upperPts, lowerPts;
        QPainterPath midPath;
        bool midStarted = false;
        for (int i = startIdx; i < endIdx; ++i) {
            if (std::isnan(m_bb.upper[i]) || std::isnan(m_bb.lower[i])) continue;
            const int x = idxToX(i);
            upperPts << QPoint(x, priceToY(m_bb.upper[i]));
            lowerPts << QPoint(x, priceToY(m_bb.lower[i]));
            const QPoint mp(x, priceToY(m_bb.middle[i]));
            if (!midStarted) { midPath.moveTo(mp); midStarted = true; }
            else midPath.lineTo(mp);
        }
        if (upperPts.size() >= 2) {
            QPolygon bandPoly = upperPts;
            for (int i = lowerPts.size() - 1; i >= 0; --i) bandPoly << lowerPts[i];
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(138, 92, 246, 30));
            p.drawPolygon(bandPoly);
            p.setBrush(Qt::NoBrush);

            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(QColor("#8A5CF6"), 1.0));
            p.drawPolyline(upperPts);
            p.drawPolyline(lowerPts);
            p.setPen(QPen(QColor(138, 92, 246, 150), 1.0, Qt::DashLine));
            p.drawPath(midPath);
            p.setRenderHint(QPainter::Antialiasing, false);
        }
    }

    // Candles + Volume bars
    const int bodyW = std::max(1, static_cast<int>(stepX * 0.65));
    for (int i = startIdx; i < endIdx; ++i) {
        const auto& c = m_series.candles[i];
        const int x = idxToX(i);
        const bool isUp = c.close >= c.open;
        const QColor col = isUp ? ThemeColors::Green : ThemeColors::Red;

        p.setPen(col);
        p.drawLine(x, priceToY(c.high), x, priceToY(c.low));

        const int yOpen = priceToY(c.open);
        const int yClose = priceToY(c.close);
        const int topY = std::min(yOpen, yClose);
        const int h = std::max(1, std::abs(yClose - yOpen));
        p.fillRect(x - bodyW / 2, topY, bodyW, h, col);

        const int vh = static_cast<int>((c.volume / maxVol) * volRect.height());
        QColor vCol = col;
        vCol.setAlpha(110);
        p.fillRect(x - bodyW / 2, volRect.bottom() - vh, bodyW, vh, vCol);
    }

    // Moving Averages (20, 50, 60, 100, 120, 200)
    if (m_showSma) {
        auto drawMa = [&](const std::vector<double>& ma, const QColor& color) {
            QPainterPath path;
            bool started = false;
            for (int i = startIdx; i < endIdx; ++i) {
                if (i >= static_cast<int>(ma.size()) || std::isnan(ma[i])) { started = false; continue; }
                const QPoint pt(idxToX(i), priceToY(ma[i]));
                if (!started) { path.moveTo(pt); started = true; }
                else path.lineTo(pt);
            }
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(color, 1.5));
            p.drawPath(path);
            p.setRenderHint(QPainter::Antialiasing, false);
        };
        for (const auto& ma : m_mas) {
            if (ma.enabled) {
                drawMa(ma.values, ma.color);
            }
        }
    }

    // Signal markers (▲ / ▼ analytical tags: GC, DC, OS, OB)
    if (m_showSignals) {
        p.setRenderHint(QPainter::Antialiasing, true);
        for (const auto& sig : m_signals) {
            if (sig.barIndex < startIdx || sig.barIndex >= endIdx) continue;
            const auto& c = m_series.candles[sig.barIndex];
            const int x = idxToX(sig.barIndex);
            if (sig.isBullish) {
                const int y = std::min(priceRect.bottom() - 4, priceToY(c.low) + 12);
                QPolygon tri;
                tri << QPoint(x, y - 7) << QPoint(x - 5, y + 2) << QPoint(x + 5, y + 2);
                p.setBrush(ThemeColors::Green);
                p.setPen(Qt::NoPen);
                p.drawPolygon(tri);
                p.setPen(ThemeColors::Green);
                p.drawText(x - 8, y + 13, QString::fromStdString(sig.label));
            } else {
                const int y = std::max(priceRect.top() + 12, priceToY(c.high) - 12);
                QPolygon tri;
                tri << QPoint(x, y + 7) << QPoint(x - 5, y - 2) << QPoint(x + 5, y - 2);
                p.setBrush(ThemeColors::Red);
                p.setPen(Qt::NoPen);
                p.drawPolygon(tri);
                p.setPen(ThemeColors::Red);
                p.drawText(x - 8, y - 5, QString::fromStdString(sig.label));
            }
        }
        p.setBrush(Qt::NoBrush);
        p.setRenderHint(QPainter::Antialiasing, false);
    }

    // Regular Market Close (본장 최종가) dashed reference line + Amber pill
    if (m_series.regularMarketPrice > 0.0 &&
        m_series.regularMarketPrice >= minPrice && m_series.regularMarketPrice <= maxPrice) {
        const int regY = priceToY(m_series.regularMarketPrice);
        p.setPen(QPen(ThemeColors::Amber, 1, Qt::DashLine));
        p.drawLine(priceRect.left(), regY, priceRect.right(), regY);
        if (m_series.isIntraday || m_series.extendedPrice > 0.0) {
            const QRect regPill(priceRect.right() + 2, regY - 9, rightAxisW - 4, 18);
            p.fillRect(regPill, ThemeColors::Amber);
            p.setPen(QColor("#000000"));
            p.drawText(regPill, Qt::AlignCenter,
                       "본" + QString::number(m_series.regularMarketPrice, 'f',
                                              m_series.regularMarketPrice >= 1000.0 ? 0 : 2));
        }
    }

    // Live Last-Price horizontal line + glowing Y-axis pill
    const auto& lastBar = m_series.candles[endIdx - 1];
    const int lastY = priceToY(lastBar.close);
    const QColor liveCol = lastBar.close >= lastBar.open ? ThemeColors::Green : ThemeColors::Red;
    p.setPen(QPen(liveCol, 1, Qt::DotLine));
    p.drawLine(priceRect.left(), lastY, priceRect.right(), lastY);
    const QRect pill(priceRect.right() + 2, lastY - 9, rightAxisW - 4, 18);
    p.fillRect(pill, liveCol);
    p.setPen(QColor("#000000"));
    p.drawText(pill, Qt::AlignCenter, QString::number(lastBar.close, 'f', lastBar.close >= 1000.0 ? 0 : 2));

    // RSI(14) Sub-Chart
    if (m_showRsi && rsiRect.isValid()) {
        p.fillRect(rsiRect, QColor("#05070A"));
        p.setPen(ThemeColors::GridLine);
        p.drawRect(rsiRect);

        auto rsiToY = [&](double v) {
            return rsiRect.bottom() - static_cast<int>((std::clamp(v, 0.0, 100.0) / 100.0) * rsiRect.height());
        };
        const int y70 = rsiToY(70.0);
        const int y30 = rsiToY(30.0);
        p.fillRect(QRect(rsiRect.left() + 1, rsiRect.top() + 1, rsiRect.width() - 1, y70 - rsiRect.top()),
                   QColor(255, 59, 48, 28));
        p.fillRect(QRect(rsiRect.left() + 1, y30, rsiRect.width() - 1, rsiRect.bottom() - y30),
                   QColor(0, 210, 106, 28));

        p.setPen(QPen(QColor(255, 59, 48, 120), 1, Qt::DashLine));
        p.drawLine(rsiRect.left(), y70, rsiRect.right(), y70);
        p.setPen(QPen(QColor(0, 210, 106, 120), 1, Qt::DashLine));
        p.drawLine(rsiRect.left(), y30, rsiRect.right(), y30);

        QPainterPath rsiPath;
        bool started = false;
        for (int i = startIdx; i < endIdx; ++i) {
            if (std::isnan(m_rsi14[i])) { started = false; continue; }
            const QPoint pt(idxToX(i), rsiToY(m_rsi14[i]));
            if (!started) { rsiPath.moveTo(pt); started = true; }
            else rsiPath.lineTo(pt);
        }
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(QColor("#F59E0B"), 1.6));
        p.drawPath(rsiPath);
        p.setRenderHint(QPainter::Antialiasing, false);

        const double curRsi = m_rsi14[endIdx - 1];
        p.setPen(ThemeColors::Amber);
        p.drawText(rsiRect.left() + 6, rsiRect.top() + 13,
                   std::isnan(curRsi) ? "RSI(14)" : QString("RSI(14): %1").arg(curRsi, 0, 'f', 1));
        p.setPen(ThemeColors::TextMuted);
        p.drawText(rsiRect.right() + 6, y70 + 4, "70");
        p.drawText(rsiRect.right() + 6, y30 + 4, "30");
    }

    // MACD(12,26,9) Sub-Chart
    if (m_showMacd && macdRect.isValid()) {
        p.fillRect(macdRect, QColor("#05070A"));
        p.setPen(ThemeColors::GridLine);
        p.drawRect(macdRect);

        double maxAbs = 1e-6;
        for (int i = startIdx; i < endIdx; ++i) {
            if (!std::isnan(m_macd.macd[i])) maxAbs = std::max(maxAbs, std::abs(m_macd.macd[i]));
            if (!std::isnan(m_macd.signal[i])) maxAbs = std::max(maxAbs, std::abs(m_macd.signal[i]));
            if (!std::isnan(m_macd.histogram[i])) maxAbs = std::max(maxAbs, std::abs(m_macd.histogram[i]));
        }
        maxAbs *= 1.15;
        auto macdToY = [&](double v) {
            const double norm = (v + maxAbs) / (2.0 * maxAbs);
            return macdRect.bottom() - static_cast<int>(norm * macdRect.height());
        };
        const int zeroY = macdToY(0.0);
        p.setPen(QColor("#2A3140"));
        p.drawLine(macdRect.left(), zeroY, macdRect.right(), zeroY);

        for (int i = startIdx; i < endIdx; ++i) {
            if (std::isnan(m_macd.histogram[i])) continue;
            const int x = idxToX(i);
            const int y = macdToY(m_macd.histogram[i]);
            const QColor hCol = m_macd.histogram[i] >= 0 ? QColor(0, 210, 106, 170) : QColor(255, 59, 48, 170);
            p.fillRect(x - bodyW / 2, std::min(y, zeroY), bodyW, std::max(1, std::abs(y - zeroY)), hCol);
        }

        auto drawLine = [&](const std::vector<double>& vals, const QColor& col) {
            QPainterPath path;
            bool started = false;
            for (int i = startIdx; i < endIdx; ++i) {
                if (std::isnan(vals[i])) { started = false; continue; }
                const QPoint pt(idxToX(i), macdToY(vals[i]));
                if (!started) { path.moveTo(pt); started = true; }
                else path.lineTo(pt);
            }
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(col, 1.4));
            p.drawPath(path);
            p.setRenderHint(QPainter::Antialiasing, false);
        };
        drawLine(m_macd.macd, ThemeColors::Cyan);
        drawLine(m_macd.signal, ThemeColors::Amber);

        p.setPen(ThemeColors::Cyan);
        p.drawText(macdRect.left() + 6, macdRect.top() + 13, "MACD(12,26,9)");
    }

    // Legend
    int lx = 14;
    if (m_showSma) {
        for (const auto& ma : m_mas) {
            if (!ma.enabled) continue;
            p.setPen(ma.color);
            const QString tag = QString("MA%1").arg(ma.period);
            p.drawText(lx, 16, tag);
            lx += (ma.period >= 100 ? 48 : 42);
        }
    }
    if (m_showBb) {
        p.setPen(QColor("#8A5CF6")); p.drawText(lx, 16, "BB(20,2)"); lx += 64;
    }

    // Crosshair & OHLCV HUD
    if (m_mouseInside && priceRect.contains(m_mousePos)) {
        const int hoveredIdx = std::clamp(
            startIdx + static_cast<int>((m_mousePos.x() - priceRect.left()) / stepX),
            startIdx, endIdx - 1);
        const auto& c = m_series.candles[hoveredIdx];
        const int cx = idxToX(hoveredIdx);

        p.setPen(QPen(ThemeColors::Amber, 1, Qt::DashLine));
        p.drawLine(cx, priceRect.top(), cx, height() - bottomPad);
        p.drawLine(priceRect.left(), m_mousePos.y(), priceRect.right(), m_mousePos.y());

        const QString dateStr = m_series.isIntraday
                                    ? QDateTime::fromSecsSinceEpoch(c.timestampSec).toLocalTime().toString("MM-dd HH:mm") +
                                          " [" + sessionLabelKr(c.session) + "]"
                                    : QDateTime::fromSecsSinceEpoch(c.timestampSec).toString("yyyy-MM-dd");
        const QString hud = QString("%1  O:%2  H:%3  L:%4  C:%5  V:%6")
                                .arg(dateStr)
                                .arg(c.open, 0, 'f', 2)
                                .arg(c.high, 0, 'f', 2)
                                .arg(c.low, 0, 'f', 2)
                                .arg(c.close, 0, 'f', 2)
                                .arg(c.volume, 0, 'f', 0);
        p.setPen(ThemeColors::AmberBright);
        p.drawText(lx + 10, 16, hud);
    }
}

ChartWidget::ChartWidget(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(4, 4, 4, 4);
    root->setSpacing(4);

    auto* topBar = new QHBoxLayout();
    topBar->setSpacing(4);
    m_headerLabel = new QLabel("GP | DAILY CANDLESTICK + QUANT OVERLAYS", this);
    m_headerLabel->setStyleSheet("color: #FF9900; font-weight: bold;");
    topBar->addWidget(m_headerLabel, 1);

    auto makeToggle = [&](const QString& label, bool initialOn, auto setter) {
        auto* btn = new QPushButton(label, this);
        btn->setCheckable(true);
        btn->setChecked(initialOn);
        btn->setFixedWidth(48);
        auto updateStyle = [btn](bool on) {
            btn->setStyleSheet(on
                ? "background-color: #2B210E; color: #FFB733; border: 1px solid #FF9900; padding: 3px;"
                : "background-color: #10131A; color: #6E7685; border: 1px solid #2A2E35; padding: 3px;");
        };
        updateStyle(initialOn);
        connect(btn, &QPushButton::toggled, this, [updateStyle, setter](bool checked) {
            updateStyle(checked);
            setter(checked);
        });
        topBar->addWidget(btn);
    };

    m_scoreRibbon = new ScoreMixRibbon(this);
    m_canvas = new CandlestickCanvas(this);
    connect(m_canvas, &CandlestickCanvas::scoreSummaryUpdated,
            m_scoreRibbon, &ScoreMixRibbon::setScoreSummary);

    // MA dropdown menu (20, 50, 60, 100, 120, 200)
    auto* maBtn = new QPushButton("MA ▾", this);
    maBtn->setFixedWidth(54);
    maBtn->setStyleSheet("background-color: #2B210E; color: #FFB733; border: 1px solid #FF9900; padding: 3px;");
    auto* maMenu = new QMenu(maBtn);
    maMenu->setStyleSheet(
        "QMenu { background-color: #0E121A; color: #F2F2F2; border: 1px solid #FF9900; }"
        "QMenu::item:selected { background-color: #2B210E; color: #FFB733; }");

    struct MaMenuItem { int period; const char* label; bool initialOn; };
    for (const auto& item : std::vector<MaMenuItem>{
             {20,  "MA 20  (20일선 - 노랑)",   false},
             {50,  "MA 50  (50일선 - 하늘)",   true},
             {60,  "MA 60  (60일선 - 민트)",   false},
             {100, "MA 100 (100일선 - 핑크)",  true},
             {120, "MA 120 (120일선 - 라벤더)", true},
             {200, "MA 200 (200일선 - 앰버)",  true},
             {300, "MA 300 (300일선 - 실버, 5Y+)", true}}) {
        QAction* act = maMenu->addAction(QString::fromUtf8(item.label));
        act->setCheckable(true);
        act->setChecked(item.initialOn);
        connect(act, &QAction::toggled, this, [this, p = item.period](bool checked) {
            m_canvas->setMaEnabled(p, checked);
        });
    }
    maBtn->setMenu(maMenu);
    topBar->addWidget(maBtn);

    makeToggle("BB",   true,  [this](bool on) { m_canvas->setShowBb(on); });
    makeToggle("RSI",  true,  [this](bool on) { m_canvas->setShowRsi(on); });
    makeToggle("MACD", false, [this](bool on) { m_canvas->setShowMacd(on); });
    makeToggle("SIG",  true,  [this](bool on) { m_canvas->setShowSignals(on); });

    for (const QString& range : {"1D", "5D", "1M", "3M", "6M", "1Y", "5Y", "10Y"}) {
        auto* btn = new QPushButton(range, this);
        btn->setFixedWidth(34);
        connect(btn, &QPushButton::clicked, this, [this, range]() {
            QString normalized = range.toLower();
            if (normalized.endsWith('m')) normalized += 'o';
            emit rangeRequested(QString::fromStdString(m_symbol), normalized);
        });
        topBar->addWidget(btn);
    }

    root->addLayout(topBar);
    root->addWidget(m_scoreRibbon);
    root->addWidget(m_canvas, 1);
}

void ChartWidget::setPriceSeries(const ft::domain::PriceSeries& series) {
    m_symbol = series.symbol;
    if (!series.candles.empty()) {
        const auto& last = series.candles.back();
        const double regPrice = series.regularMarketPrice > 0.0 ? series.regularMarketPrice : last.close;
        const double prev = series.regularPreviousClose > 0.0
                                ? series.regularPreviousClose
                                : (series.candles.size() >= 2 ? series.candles[series.candles.size() - 2].close : last.open);
        const double regChgPct = prev > 0.0 ? ((regPrice - prev) / prev) * 100.0 : 0.0;

        QString header = QString("%1 | 본장 %2 %3 (%4%5%)")
                             .arg(QString::fromStdString(series.symbol))
                             .arg(regPrice, 0, 'f', regPrice >= 1000.0 ? 0 : 2)
                             .arg(QString::fromStdString(series.currency))
                             .arg(regChgPct >= 0 ? "+" : "")
                             .arg(regChgPct, 0, 'f', 2);

        if (series.extendedPrice > 0.0 && series.activeSession != ft::domain::MarketSession::Regular) {
            const double extChgPct = regPrice > 0.0 ? ((series.extendedPrice - regPrice) / regPrice) * 100.0 : 0.0;
            header += QString("  |  %1 %2 (%3%4%)")
                          .arg(sessionLabelKr(series.activeSession))
                          .arg(series.extendedPrice, 0, 'f', series.extendedPrice >= 1000.0 ? 0 : 2)
                          .arg(extChgPct >= 0 ? "+" : "")
                          .arg(extChgPct, 0, 'f', 2);
        }
        m_headerLabel->setText(header);
    }
    m_canvas->setPriceSeries(series);
}

void ChartWidget::updateLiveCandle(const std::string& symbol, const ft::domain::Candle& candle) {
    if (symbol != m_symbol) return;
    m_canvas->updateLastCandle(candle);
    const double prev = m_canvas->previousClose();
    const double chgPct = prev > 0.0 ? ((candle.close - prev) / prev) * 100.0 : 0.0;
    m_headerLabel->setText(QString("%1 [LIVE]  %2  (%3%4%)")
                               .arg(QString::fromStdString(symbol))
                               .arg(candle.close, 0, 'f', 2)
                               .arg(chgPct >= 0 ? "+" : "")
                               .arg(chgPct, 0, 'f', 2));
}

void ChartWidget::applyLivePriceTick(const std::string& symbol, double price,
                                     std::int64_t timestampSec,
                                     ft::domain::MarketSession session) {
    if (symbol != m_symbol || price <= 0.0) return;
    m_canvas->applyLiveTick(price, timestampSec, session);

    const double regPrice = m_canvas->regularMarketPrice() > 0.0 ? m_canvas->regularMarketPrice() : price;
    const double prev = m_canvas->previousClose();
    const double regChgPct = prev > 0.0 ? ((regPrice - prev) / prev) * 100.0 : 0.0;

    QString header = QString("%1 [WSS LIVE] | 본장 %2 %3 (%4%5%)")
                         .arg(QString::fromStdString(symbol))
                         .arg(regPrice, 0, 'f', regPrice >= 1000.0 ? 0 : 2)
                         .arg(QString::fromStdString(m_canvas->currency()))
                         .arg(regChgPct >= 0 ? "+" : "")
                         .arg(regChgPct, 0, 'f', 2);

    if (session != ft::domain::MarketSession::Regular) {
        const double extChgPct = regPrice > 0.0 ? ((price - regPrice) / regPrice) * 100.0 : 0.0;
        header += QString("  |  %1 %2 (%3%4%)")
                      .arg(sessionLabelKr(session))
                      .arg(price, 0, 'f', price >= 1000.0 ? 0 : 2)
                      .arg(extChgPct >= 0 ? "+" : "")
                      .arg(extChgPct, 0, 'f', 2);
    }
    m_headerLabel->setText(header);
}

} // namespace ft::ui
