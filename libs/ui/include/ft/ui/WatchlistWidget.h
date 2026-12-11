#pragma once

#include "ft/domain/MarketModels.h"
#include <QFrame>
#include <QStringList>
#include <QWidget>
#include <map>
#include <string>

class QGridLayout;
class QLabel;
class QLineEdit;
class QPushButton;

namespace ft::ui {

class MiniSparkline : public QWidget {
    Q_OBJECT
public:
    explicit MiniSparkline(QWidget* parent = nullptr);
    void setData(const std::vector<double>& points, bool bullish);
    void updateLiveLast(double price, bool bullish);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<double> m_points;
    bool m_bullish = true;
};

class PriceTile : public QFrame {
    Q_OBJECT
public:
    explicit PriceTile(const std::string& symbol, QWidget* parent = nullptr);

    void updateQuote(const ft::domain::Quote& quote);
    std::string symbol() const { return m_symbol; }

signals:
    void clicked(const QString& symbol);
    void removeRequested(const QString& symbol);

protected:
    void mousePressEvent(QMouseEvent* event) override;

private:
    void applyNormalStyle();

    std::string m_symbol;
    double m_lastPrice = 0.0;
    bool m_hasPrice = false;
    QLabel* m_symLabel = nullptr;
    QLabel* m_nameLabel = nullptr;
    QLabel* m_priceLabel = nullptr;
    QLabel* m_pctLabel = nullptr;
    MiniSparkline* m_sparkline = nullptr;
};

class WatchlistWidget : public QWidget {
    Q_OBJECT
public:
    explicit WatchlistWidget(QWidget* parent = nullptr);

    std::vector<std::string> symbols() const;
    void addSymbol(const std::string& normalizedSymbol);
    void removeSymbol(const std::string& normalizedSymbol);
    void updateQuote(const ft::domain::Quote& quote);

signals:
    void symbolAdded(const QString& rawInput);
    void symbolActivated(const QString& symbol);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void rebuildGrid();
    void loadSavedSymbols();
    void saveSymbols() const;

    QLineEdit* m_addInput = nullptr;
    QWidget* m_gridContainer = nullptr;
    QGridLayout* m_gridLayout = nullptr;
    std::vector<std::string> m_order;
    std::map<std::string, PriceTile*> m_tiles;
    int m_lastColumns = 0;
};

} // namespace ft::ui
