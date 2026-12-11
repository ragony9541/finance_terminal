#include "ft/ui/BacktestWidget.h"
#include "ft/ui/Theme.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <limits>

namespace ft::ui {

EquityCurveCanvas::EquityCurveCanvas(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(180);
}

void EquityCurveCanvas::setResult(const ft::domain::BacktestResult& result) {
    m_result = result;
    update();
}

void EquityCurveCanvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), ThemeColors::Background);

    const auto& curve = m_result.curve;
    if (curve.size() < 2) {
        p.setPen(ThemeColors::TextMuted);
        p.drawText(rect(), Qt::AlignCenter, "Run '<TICKER> BT' to compare Strategy vs Buy & Hold (70% IS / 30% OOS)");
        return;
    }

    const QRect area(12, 24, width() - 80, height() - 36);
    double minEq = std::numeric_limits<double>::max();
    double maxEq = std::numeric_limits<double>::lowest();
    int oosStartIdx = static_cast<int>(curve.size()) - 1;

    for (int i = 0; i < static_cast<int>(curve.size()); ++i) {
        minEq = std::min({minEq, curve[i].strategyEquity, curve[i].buyHoldEquity});
        maxEq = std::max({maxEq, curve[i].strategyEquity, curve[i].buyHoldEquity});
        if (curve[i].isOutOfSample && oosStartIdx == static_cast<int>(curve.size()) - 1) {
            oosStartIdx = i;
        }
    }
    if (maxEq <= minEq) maxEq = minEq + 1.0;

    auto toX = [&](int i) {
        return area.left() + static_cast<int>((static_cast<double>(i) / (curve.size() - 1)) * area.width());
    };
    auto toY = [&](double eq) {
        return area.bottom() - static_cast<int>(((eq - minEq) / (maxEq - minEq)) * area.height());
    };

    // Out-of-sample shaded region (last 30%)
    const int oosX = toX(oosStartIdx);
    p.fillRect(QRect(oosX, area.top(), area.right() - oosX, area.height()), QColor(255, 153, 0, 22));
    p.setPen(QPen(ThemeColors::Amber, 1, Qt::DashLine));
    p.drawLine(oosX, area.top(), oosX, area.bottom());

    p.setPen(ThemeColors::GridLine);
    p.drawRect(area);

    // Draw Buy & Hold (Cyan) and Strategy (Amber)
    QPainterPath bhPath, stPath;
    for (int i = 0; i < static_cast<int>(curve.size()); ++i) {
        const int x = toX(i);
        const QPoint bhPt(x, toY(curve[i].buyHoldEquity));
        const QPoint stPt(x, toY(curve[i].strategyEquity));
        if (i == 0) {
            bhPath.moveTo(bhPt);
            stPath.moveTo(stPt);
        } else {
            bhPath.lineTo(bhPt);
            stPath.lineTo(stPt);
        }
    }

    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(ThemeColors::Cyan, 1.5));
    p.drawPath(bhPath);
    p.setPen(QPen(ThemeColors::Amber, 2.0));
    p.drawPath(stPath);
    p.setRenderHint(QPainter::Antialiasing, false);

    // Labels
    p.setPen(ThemeColors::Amber);
    p.drawText(16, 16, "STRATEGY");
    p.setPen(ThemeColors::Cyan);
    p.drawText(95, 16, "BUY & HOLD");
    p.setPen(ThemeColors::AmberBright);
    p.drawText(oosX + 6, area.top() + 14, "OUT-OF-SAMPLE (30%)");

    p.setPen(ThemeColors::TextMuted);
    p.drawText(area.right() + 4, area.top() + 10, QString("$%1k").arg(maxEq / 1000.0, 0, 'f', 0));
    p.drawText(area.right() + 4, area.bottom(), QString("$%1k").arg(minEq / 1000.0, 0, 'f', 0));
}

BacktestWidget::BacktestWidget(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(4, 4, 4, 4);
    root->setSpacing(4);

    auto* controls = new QHBoxLayout();
    m_titleLabel = new QLabel("BT | 10Y BACKTEST (0.1% FEE+SLIP, NEXT-BAR FILL, 70/30 OOS)", this);
    m_titleLabel->setStyleSheet("color: #FF9900; font-weight: bold;");

    m_strategyCombo = new QComboBox(this);
    m_strategyCombo->addItem("50/200 SMA Golden Cross", static_cast<int>(ft::domain::StrategyType::MaCross50_200));
    m_strategyCombo->addItem("RSI(14) Mean Reversion", static_cast<int>(ft::domain::StrategyType::RsiMeanReversion));
    m_strategyCombo->addItem("Bollinger(20,2) Breakout", static_cast<int>(ft::domain::StrategyType::BollingerBreakout));
    m_strategyCombo->addItem("63-Day Momentum", static_cast<int>(ft::domain::StrategyType::Momentum63d));

    m_runBtn = new QPushButton("RUN BT", this);
    connect(m_runBtn, &QPushButton::clicked, this, [this]() {
        emit runBacktestRequested(QString::fromStdString(m_symbol), selectedStrategy());
    });

    controls->addWidget(m_titleLabel, 1);
    controls->addWidget(m_strategyCombo);
    controls->addWidget(m_runBtn);

    m_metricsTable = new QTableWidget(5, 7, this);
    m_metricsTable->setHorizontalHeaderLabels({"SEGMENT", "RETURN %", "CAGR %", "SHARPE", "MAX DD %", "WIN %", "TRADES"});
    m_metricsTable->verticalHeader()->setVisible(false);
    m_metricsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_metricsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_metricsTable->setMaximumHeight(165);

    m_curveCanvas = new EquityCurveCanvas(this);

    root->addLayout(controls);
    root->addWidget(m_metricsTable);
    root->addWidget(m_curveCanvas, 1);
}

void BacktestWidget::setSymbol(const std::string& symbol) {
    m_symbol = symbol;
    m_titleLabel->setText(QString("BT | %1 — 10Y BACKTEST (0.1% COST, NEXT-BAR FILL, 70/30 OOS)")
                              .arg(QString::fromStdString(symbol)));
}

ft::domain::StrategyType BacktestWidget::selectedStrategy() const {
    return static_cast<ft::domain::StrategyType>(m_strategyCombo->currentData().toInt());
}

void BacktestWidget::setResult(const ft::domain::BacktestResult& result) {
    if (!result.errorMessage.empty()) {
        m_titleLabel->setText("BT ERROR: " + QString::fromStdString(result.errorMessage));
        return;
    }
    m_symbol = result.symbol;
    m_titleLabel->setText(QString("BT | %1 — %2 (Fee+Slip 0.1% | 70/30 OOS)")
                              .arg(QString::fromStdString(result.symbol))
                              .arg(QString::fromStdString(result.strategyName)));

    auto fillRow = [&](int row, const QString& label, const ft::domain::BacktestMetrics& m) {
        m_metricsTable->setItem(row, 0, new QTableWidgetItem(label));
        auto* retItem = new QTableWidgetItem(QString("%1%2%").arg(m.totalReturnPct >= 0 ? "+" : "")
                                                 .arg(m.totalReturnPct, 0, 'f', 2));
        retItem->setForeground(m.totalReturnPct >= 0 ? ThemeColors::Green : ThemeColors::Red);
        m_metricsTable->setItem(row, 1, retItem);
        m_metricsTable->setItem(row, 2, new QTableWidgetItem(QString("%1%").arg(m.cagrPct, 0, 'f', 2)));
        m_metricsTable->setItem(row, 3, new QTableWidgetItem(QString::number(m.sharpeRatio, 'f', 2)));
        auto* ddItem = new QTableWidgetItem(QString("%1%").arg(m.maxDrawdownPct, 0, 'f', 2));
        ddItem->setForeground(ThemeColors::Red);
        m_metricsTable->setItem(row, 4, ddItem);
        m_metricsTable->setItem(row, 5, new QTableWidgetItem(QString("%1%").arg(m.winRatePct, 0, 'f', 1)));
        m_metricsTable->setItem(row, 6, new QTableWidgetItem(QString::number(m.tradeCount)));
    };

    fillRow(0, "FULL STRATEGY", result.fullStrategy);
    fillRow(1, "FULL BUY & HOLD", result.fullBuyHold);
    fillRow(2, "IN-SAMPLE (70%)", result.inSampleStrategy);
    fillRow(3, "OUT-OF-SAMPLE (30%)", result.outOfSampleStrategy);
    fillRow(4, "OOS BUY & HOLD", result.outOfSampleBuyHold);

    m_curveCanvas->setResult(result);
}

} // namespace ft::ui
