#pragma once

#include "ft/domain/MarketModels.h"
#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;

namespace ft::ui {

class EquityCurveCanvas : public QWidget {
    Q_OBJECT
public:
    explicit EquityCurveCanvas(QWidget* parent = nullptr);
    void setResult(const ft::domain::BacktestResult& result);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    ft::domain::BacktestResult m_result;
};

class BacktestWidget : public QWidget {
    Q_OBJECT
public:
    explicit BacktestWidget(QWidget* parent = nullptr);

    void setSymbol(const std::string& symbol);
    void setResult(const ft::domain::BacktestResult& result);
    ft::domain::StrategyType selectedStrategy() const;

signals:
    void runBacktestRequested(const QString& symbol, ft::domain::StrategyType strategy);

private:
    std::string m_symbol = "NVDA";
    QLabel* m_titleLabel = nullptr;
    QComboBox* m_strategyCombo = nullptr;
    QPushButton* m_runBtn = nullptr;
    QTableWidget* m_metricsTable = nullptr;
    EquityCurveCanvas* m_curveCanvas = nullptr;
};

} // namespace ft::ui
