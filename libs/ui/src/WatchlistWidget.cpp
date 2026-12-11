#include "ft/ui/WatchlistWidget.h"
#include "ft/ui/Theme.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <limits>

namespace ft::ui {

MiniSparkline::MiniSparkline(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(48);
    setMaximumHeight(64);
}

void MiniSparkline::setData(const std::vector<double>& points, bool bullish) {
    if (!points.empty()) {
        m_points = points;
    }
    m_bullish = bullish;
    update();
}

void MiniSparkline::updateLiveLast(double price, bool bullish) {
    m_bullish = bullish;
    if (!m_points.empty() && price > 0.0) {
        m_points.back() = price;
        update();
    }
}

void MiniSparkline::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor("#06080C"));

    if (m_points.size() < 2) {
        p.setPen(ThemeColors::TextMuted);
        p.drawText(rect(), Qt::AlignCenter, "...");
        return;
    }

    const QRect area = rect().adjusted(4, 6, -8, -6);
    double minV = std::numeric_limits<double>::max();
    double maxV = std::numeric_limits<double>::lowest();
    for (double v : m_points) {
        minV = std::min(minV, v);
        maxV = std::max(maxV, v);
    }
    if (maxV <= minV) maxV = minV + 1.0;

    auto toX = [&](std::size_t i) {
        return area.left() + (static_cast<double>(i) / static_cast<double>(m_points.size() - 1)) * area.width();
    };
    auto toY = [&](double v) {
        return area.bottom() - ((v - minV) / (maxV - minV)) * area.height();
    };

    const QColor lineCol = m_bullish ? ThemeColors::Green : ThemeColors::Red;

    // Dotted baseline at starting price
    const double baseY = toY(m_points.front());
    p.setPen(QPen(QColor("#262D3A"), 1, Qt::DashLine));
    p.drawLine(QPointF(area.left(), baseY), QPointF(area.right(), baseY));

    QPainterPath linePath;
    QPainterPath fillPath;
    for (std::size_t i = 0; i < m_points.size(); ++i) {
        const QPointF pt(toX(i), toY(m_points[i]));
        if (i == 0) {
            linePath.moveTo(pt);
            fillPath.moveTo(QPointF(pt.x(), area.bottom()));
            fillPath.lineTo(pt);
        } else {
            linePath.lineTo(pt);
            fillPath.lineTo(pt);
        }
    }
    fillPath.lineTo(QPointF(toX(m_points.size() - 1), area.bottom()));
    fillPath.closeSubpath();

    QLinearGradient grad(0, area.top(), 0, area.bottom());
    QColor topC = lineCol;
    topC.setAlpha(85);
    QColor botC = lineCol;
    botC.setAlpha(5);
    grad.setColorAt(0.0, topC);
    grad.setColorAt(1.0, botC);

    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawPath(fillPath);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(lineCol, 1.8));
    p.drawPath(linePath);

    // Glowing live dot on latest point
    const QPointF lastPt(toX(m_points.size() - 1), toY(m_points.back()));
    QColor halo = lineCol;
    halo.setAlpha(90);
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(lastPt, 5.0, 5.0);
    p.setBrush(lineCol);
    p.drawEllipse(lastPt, 2.5, 2.5);
}

PriceTile::PriceTile(const std::string& symbol, QWidget* parent)
    : QFrame(parent), m_symbol(symbol) {
    setCursor(Qt::PointingHandCursor);
    setMinimumSize(180, 136);
    setMaximumHeight(152);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 7, 10, 7);
    root->setSpacing(2);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(4);
    m_symLabel = new QLabel(QString::fromStdString(symbol), this);
    m_symLabel->setStyleSheet("color: #FF9900; font-size: 13px; font-weight: bold; background: transparent;");

    auto* rmBtn = new QPushButton("×", this);
    rmBtn->setFixedSize(18, 18);
    rmBtn->setStyleSheet(
        "QPushButton { background: transparent; color: #6E7685; border: none; padding: 0; font-size: 13px; }"
        "QPushButton:hover { color: #FF3B30; }");
    connect(rmBtn, &QPushButton::clicked, this, [this]() {
        emit removeRequested(QString::fromStdString(m_symbol));
    });

    topRow->addWidget(m_symLabel, 1);
    topRow->addWidget(rmBtn);

    m_nameLabel = new QLabel("Loading...", this);
    m_nameLabel->setStyleSheet("color: #7E8899; font-size: 10px; background: transparent;");

    auto* bottomRow = new QHBoxLayout();
    m_priceLabel = new QLabel("--", this);
    m_priceLabel->setStyleSheet("color: #F2F2F2; font-size: 17px; font-weight: bold; background: transparent;");

    m_pctLabel = new QLabel("0.00%", this);
    m_pctLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_pctLabel->setStyleSheet("color: #8A93A2; font-size: 12px; font-weight: bold; background: transparent;");

    bottomRow->addWidget(m_priceLabel, 1);
    bottomRow->addWidget(m_pctLabel);

    m_sparkline = new MiniSparkline(this);

    root->addLayout(topRow);
    root->addWidget(m_nameLabel);
    root->addLayout(bottomRow);
    root->addWidget(m_sparkline, 1);

    applyNormalStyle();
}

void PriceTile::applyNormalStyle() {
    setStyleSheet("PriceTile { background-color: #0B0E14; border: 1px solid #252C38; border-radius: 3px; }"
                  "PriceTile:hover { border: 1px solid #FF9900; }");
}

void PriceTile::updateQuote(const ft::domain::Quote& q) {
    if (!q.name.empty()) {
        m_nameLabel->setText(QString::fromStdString(q.name).left(20));
    }

    const int decimals = q.price >= 1000.0 ? 1 : (q.price >= 10.0 ? 2 : 4);
    m_priceLabel->setText(QString::number(q.price, 'f', decimals));

    const bool up = q.changePct >= 0.0;
    const QString pctText = QString("%1%2%").arg(up ? "+" : "").arg(q.changePct, 0, 'f', 2);
    m_pctLabel->setText(pctText);
    m_pctLabel->setStyleSheet(
        up ? "color: #00D26A; background-color: #0D2618; padding: 2px 5px; border-radius: 2px; font-weight: bold;"
           : "color: #FF3B30; background-color: #2A1012; padding: 2px 5px; border-radius: 2px; font-weight: bold;");

    // Update visual mini sparkline chart
    if (!q.sparkline.empty()) {
        m_sparkline->setData(q.sparkline, up);
    } else {
        m_sparkline->updateLiveLast(q.price, up);
    }

    // Flash tile border & background when price moves
    if (m_hasPrice && q.price != m_lastPrice) {
        const bool tickedUp = q.price > m_lastPrice;
        setStyleSheet(tickedUp
            ? "PriceTile { background-color: #0E2A1A; border: 1px solid #00D26A; border-radius: 3px; }"
            : "PriceTile { background-color: #2D1114; border: 1px solid #FF3B30; border-radius: 3px; }");
        QTimer::singleShot(450, this, &PriceTile::applyNormalStyle);
    }
    m_lastPrice = q.price;
    m_hasPrice = true;
}

void PriceTile::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        emit clicked(QString::fromStdString(m_symbol));
    }
    QFrame::mousePressEvent(event);
}

WatchlistWidget::WatchlistWidget(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(4, 4, 4, 4);
    root->setSpacing(6);

    auto* topBar = new QHBoxLayout();
    m_addInput = new QLineEdit(this);
    m_addInput->setPlaceholderText("Add ticker (e.g. TSLA, AAPL, 삼성전자, SOL)...");
    auto* addBtn = new QPushButton("+ ADD", this);
    addBtn->setFixedWidth(64);

    auto submit = [this]() {
        const QString txt = m_addInput->text().trimmed();
        if (!txt.isEmpty()) {
            emit symbolAdded(txt);
            m_addInput->clear();
        }
    };
    connect(m_addInput, &QLineEdit::returnPressed, this, submit);
    connect(addBtn, &QPushButton::clicked, this, submit);

    topBar->addWidget(m_addInput, 1);
    topBar->addWidget(addBtn);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    m_gridContainer = new QWidget(scroll);
    m_gridLayout = new QGridLayout(m_gridContainer);
    m_gridLayout->setContentsMargins(2, 2, 2, 2);
    m_gridLayout->setSpacing(6);
    m_gridLayout->setAlignment(Qt::AlignTop);
    scroll->setWidget(m_gridContainer);

    root->addLayout(topBar);
    root->addWidget(scroll, 1);

    loadSavedSymbols();
    rebuildGrid();
}

std::vector<std::string> WatchlistWidget::symbols() const {
    return m_order;
}

void WatchlistWidget::addSymbol(const std::string& normalizedSymbol) {
    if (normalizedSymbol.empty() || m_tiles.count(normalizedSymbol)) return;
    m_order.push_back(normalizedSymbol);
    auto* tile = new PriceTile(normalizedSymbol, m_gridContainer);
    connect(tile, &PriceTile::clicked, this, &WatchlistWidget::symbolActivated);
    connect(tile, &PriceTile::removeRequested, this, [this](const QString& sym) {
        removeSymbol(sym.toStdString());
    });
    m_tiles[normalizedSymbol] = tile;
    saveSymbols();
    rebuildGrid();
}

void WatchlistWidget::removeSymbol(const std::string& normalizedSymbol) {
    auto it = m_tiles.find(normalizedSymbol);
    if (it == m_tiles.end()) return;
    m_gridLayout->removeWidget(it->second);
    it->second->deleteLater();
    m_tiles.erase(it);
    m_order.erase(std::remove(m_order.begin(), m_order.end(), normalizedSymbol), m_order.end());
    saveSymbols();
    rebuildGrid();
}

void WatchlistWidget::updateQuote(const ft::domain::Quote& quote) {
    auto it = m_tiles.find(quote.symbol);
    if (it != m_tiles.end() && it->second) {
        it->second->updateQuote(quote);
    }
}

void WatchlistWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    const int cols = std::max(1, width() / 185);
    if (cols != m_lastColumns) {
        rebuildGrid();
    }
}

void WatchlistWidget::rebuildGrid() {
    const int cols = std::max(1, width() / 185);
    m_lastColumns = cols;

    for (auto& [sym, tile] : m_tiles) {
        m_gridLayout->removeWidget(tile);
    }

    int idx = 0;
    for (const auto& sym : m_order) {
        auto it = m_tiles.find(sym);
        if (it == m_tiles.end()) continue;
        m_gridLayout->addWidget(it->second, idx / cols, idx % cols);
        ++idx;
    }
}

void WatchlistWidget::loadSavedSymbols() {
    QSettings settings("FinanceTerminal", "Desktop");
    QStringList saved = settings.value("watchlist/symbols").toStringList();
    if (saved.isEmpty()) {
        saved = {"NVDA", "TSLA", "AAPL", "MSFT", "005930.KS", "000660.KS", "BTCUSDT", "ETHUSDT"};
    }
    for (const QString& s : saved) {
        const std::string sym = s.toStdString();
        if (!sym.empty() && !m_tiles.count(sym)) {
            m_order.push_back(sym);
            auto* tile = new PriceTile(sym, m_gridContainer);
            connect(tile, &PriceTile::clicked, this, &WatchlistWidget::symbolActivated);
            connect(tile, &PriceTile::removeRequested, this, [this](const QString& rem) {
                removeSymbol(rem.toStdString());
            });
            m_tiles[sym] = tile;
        }
    }
}

void WatchlistWidget::saveSymbols() const {
    QStringList list;
    for (const auto& sym : m_order) {
        list << QString::fromStdString(sym);
    }
    QSettings settings("FinanceTerminal", "Desktop");
    settings.setValue("watchlist/symbols", list);
}

} // namespace ft::ui
