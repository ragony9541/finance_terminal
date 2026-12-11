#pragma once

#include "ft/domain/Indicators.h"
#include "ft/domain/MarketModels.h"
#include <QPoint>
#include <QWidget>
#include <vector>

class QLabel;

namespace ft::ui {

// High-impact visual SCORE MIX gauge ribbon (Bull/Bear meter + 5 indicator cards)
class ScoreMixRibbon : public QWidget {
    Q_OBJECT
public:
    explicit ScoreMixRibbon(QWidget* parent = nullptr);
    void setScoreSummary(const ft::domain::TechnicalScoreSummary& summary);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    ft::domain::TechnicalScoreSummary m_summary;
};

class CandlestickCanvas : public QWidget {
    Q_OBJECT
public:
    explicit CandlestickCanvas(QWidget* parent = nullptr);

    void setPriceSeries(const ft::domain::PriceSeries& series);
    void updateLastCandle(const ft::domain::Candle& candle);
    void applyLiveTick(double price, std::int64_t timestampSec, ft::domain::MarketSession session);
    double previousClose() const;
    double regularMarketPrice() const { return m_series.regularMarketPrice; }
    std::string currency() const { return m_series.currency; }

    void setShowSma(bool on)     { m_showSma = on; update(); }
    void setMaEnabled(int period, bool on);
    void setShowBb(bool on)      { m_showBb = on; update(); }
    void setShowRsi(bool on)     { m_showRsi = on; update(); }
    void setShowMacd(bool on)    { m_showMacd = on; update(); }
    void setShowSignals(bool on) { m_showSignals = on; update(); }

    const ft::domain::TechnicalScoreSummary& scoreSummary() const { return m_scoreSummary; }

signals:
    void scoreSummaryUpdated(const ft::domain::TechnicalScoreSummary& summary);

protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    void recomputeIndicators();

    struct MaOverlay {
        int period = 50;
        QColor color;
        bool enabled = false;
        std::vector<double> values;
    };

    ft::domain::PriceSeries m_series;
    std::vector<MaOverlay> m_mas;
    std::vector<double> m_sma50;
    std::vector<double> m_sma200;
    ft::domain::BollingerSeries m_bb;
    std::vector<double> m_rsi14;
    ft::domain::MacdSeries m_macd;
    std::vector<ft::domain::SignalMarker> m_signals;
    ft::domain::TechnicalScoreSummary m_scoreSummary;

    bool m_showSma = true;
    bool m_showBb = true;
    bool m_showRsi = true;
    bool m_showMacd = false;
    bool m_showSignals = true;

    int m_visibleCount = 130;
    int m_rightOffset = 0;
    bool m_dragging = false;
    QPoint m_lastDragPos;
    QPoint m_mousePos;
    bool m_mouseInside = false;
};

class ChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit ChartWidget(QWidget* parent = nullptr);

    void setPriceSeries(const ft::domain::PriceSeries& series);
    void updateLiveCandle(const std::string& symbol, const ft::domain::Candle& candle);
    void applyLivePriceTick(const std::string& symbol, double price, std::int64_t timestampSec,
                            ft::domain::MarketSession session);
    std::string currentSymbol() const { return m_symbol; }

signals:
    void rangeRequested(const QString& symbol, const QString& range);

private:
    std::string m_symbol = "NVDA";
    QLabel* m_headerLabel = nullptr;
    ScoreMixRibbon* m_scoreRibbon = nullptr;
    CandlestickCanvas* m_canvas = nullptr;
};

} // namespace ft::ui
