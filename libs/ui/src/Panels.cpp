#include "ft/ui/Panels.h"
#include "ft/ui/Theme.h"

#include <QDesktopServices>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QTableWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace ft::ui {

OverviewWidget::OverviewWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    m_table = new QTableWidget(0, 5, this);
    m_table->setHorizontalHeaderLabels({"REGION", "SYMBOL", "NAME", "LAST", "CHG %"});
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);

    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (auto* item = m_table->item(row, 1)) {
            emit symbolActivated(item->text());
        }
    });

    layout->addWidget(m_table);
}

void OverviewWidget::upsertQuote(const ft::domain::Quote& q) {
    int row = -1;
    if (auto it = m_symbolRow.find(q.symbol); it != m_symbolRow.end()) {
        row = it->second;
    } else {
        row = m_table->rowCount();
        m_table->insertRow(row);
        m_symbolRow[q.symbol] = row;
    }

    auto* regItem = new QTableWidgetItem(QString::fromStdString(q.region));
    regItem->setForeground(ThemeColors::Amber);
    m_table->setItem(row, 0, regItem);

    auto* symItem = new QTableWidgetItem(QString::fromStdString(q.symbol));
    symItem->setForeground(ThemeColors::Cyan);
    m_table->setItem(row, 1, symItem);

    if (!q.name.empty() || !m_table->item(row, 2)) {
        m_table->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(q.name.empty() ? q.symbol : q.name)));
    }
    auto* priceItem = new QTableWidgetItem(QString::number(q.price, 'f', q.price >= 1000.0 ? 1 : 2));
    m_table->setItem(row, 3, priceItem);

    auto* pctItem = new QTableWidgetItem(QString("%1%2%").arg(q.changePct >= 0 ? "+" : "")
                                             .arg(q.changePct, 0, 'f', 2));
    pctItem->setForeground(q.changePct >= 0 ? ThemeColors::Green : ThemeColors::Red);
    m_table->setItem(row, 4, pctItem);

    // Price tick flash effect (Green on uptick, Red on downtick)
    auto prevIt = m_lastPrices.find(q.symbol);
    if (prevIt != m_lastPrices.end() && prevIt->second != q.price) {
        const QColor flashBg = (q.price > prevIt->second)
                                   ? QColor(0, 210, 106, 95)
                                   : QColor(255, 59, 48, 95);
        priceItem->setBackground(flashBg);
        pctItem->setBackground(flashBg);
        QTimer::singleShot(450, this, [this, row]() {
            if (row < m_table->rowCount()) {
                if (auto* p = m_table->item(row, 3)) p->setBackground(Qt::NoBrush);
                if (auto* c = m_table->item(row, 4)) c->setBackground(Qt::NoBrush);
            }
        });
    }
    m_lastPrices[q.symbol] = q.price;
}

DescriptionWidget::DescriptionWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    m_title = new QLabel("DES | SECURITY DESCRIPTION", this);
    m_title->setStyleSheet("color: #FF9900; font-weight: bold;");

    m_kvTable = new QTableWidget(7, 2, this);
    m_kvTable->setHorizontalHeaderLabels({"FIELD", "VALUE"});
    m_kvTable->verticalHeader()->setVisible(false);
    m_kvTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_kvTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

    m_summary = new QPlainTextEdit(this);
    m_summary->setReadOnly(true);
    m_summary->setMaximumHeight(90);

    layout->addWidget(m_title);
    layout->addWidget(m_kvTable, 1);
    layout->addWidget(m_summary);
}

void DescriptionWidget::setDescription(const ft::domain::SecurityDescription& d) {
    m_title->setText(QString("DES | %1 — %2")
                         .arg(QString::fromStdString(d.symbol))
                         .arg(QString::fromStdString(d.name)));

    auto setRow = [&](int r, const QString& k, const QString& v, const QColor& color = ThemeColors::TextPrimary) {
        auto* kItem = new QTableWidgetItem(k);
        kItem->setForeground(ThemeColors::Amber);
        auto* vItem = new QTableWidgetItem(v);
        vItem->setForeground(color);
        m_kvTable->setItem(r, 0, kItem);
        m_kvTable->setItem(r, 1, vItem);
    };

    setRow(0, "EXCHANGE", QString::fromStdString(d.exchange));
    setRow(1, "INSTRUMENT", QString::fromStdString(d.sector));
    setRow(2, "LAST PRICE", QString("%1 %2").arg(d.price, 0, 'f', 2).arg(QString::fromStdString(d.currency)),
           ThemeColors::AmberBright);
    setRow(3, "DAY CHANGE", QString("%1%2%").arg(d.changePct >= 0 ? "+" : "").arg(d.changePct, 0, 'f', 2),
           d.changePct >= 0 ? ThemeColors::Green : ThemeColors::Red);
    setRow(4, "52W HIGH", QString::number(d.week52High, 'f', 2), ThemeColors::Green);
    setRow(5, "52W LOW", QString::number(d.week52Low, 'f', 2), ThemeColors::Red);
    setRow(6, "VOLUME", QString::number(d.volume, 'f', 0));
    m_summary->setPlainText(QString::fromStdString(d.summary));
}

MacroWidget::MacroWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    m_table = new QTableWidget(0, 5, this);
    m_table->setHorizontalHeaderLabels({"ID", "INDICATOR", "LATEST", "PREV", "SOURCE"});
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);

    layout->addWidget(m_table);
}

void MacroWidget::setIndicators(const std::vector<ft::domain::MacroIndicator>& items) {
    m_table->setRowCount(static_cast<int>(items.size()));
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const auto& ind = items[i];
        auto* idItem = new QTableWidgetItem(QString::fromStdString(ind.id));
        idItem->setForeground(ThemeColors::Amber);
        m_table->setItem(i, 0, idItem);
        m_table->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(ind.name)));
        auto* valItem = new QTableWidgetItem(
            QString("%1 %2").arg(ind.latestValue, 0, 'f', 2).arg(QString::fromStdString(ind.unit)));
        valItem->setForeground(ind.latestValue >= ind.previousValue ? ThemeColors::Green : ThemeColors::Red);
        m_table->setItem(i, 2, valItem);
        m_table->setItem(i, 3, new QTableWidgetItem(QString::number(ind.previousValue, 'f', 2)));
        m_table->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(ind.source)));
    }
}

NewsWidget::NewsWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    m_header = new QLabel("TOP | MARKET NEWS FEED (Double-click to open)", this);
    m_header->setStyleSheet("color: #FF9900; font-weight: bold;");

    m_list = new QListWidget(this);
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        const int idx = m_list->row(item);
        if (idx >= 0 && idx < static_cast<int>(m_items.size()) && !m_items[idx].url.empty()) {
            QDesktopServices::openUrl(QUrl(QString::fromStdString(m_items[idx].url)));
        }
    });

    layout->addWidget(m_header);
    layout->addWidget(m_list, 1);
}

void NewsWidget::setNews(const std::string& symbol, const std::vector<ft::domain::NewsItem>& items) {
    m_items = items;
    m_header->setText(QString("NEWS | %1 (%2 headlines — double-click to open)")
                          .arg(symbol.empty() ? "TOP GLOBAL" : QString::fromStdString(symbol))
                          .arg(items.size()));
    m_list->clear();
    for (const auto& n : items) {
        m_list->addItem(QString("[%1] %2")
                            .arg(QString::fromStdString(n.publishedAt).left(16))
                            .arg(QString::fromStdString(n.title)));
    }
}

FilingsWidget::FilingsWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    m_header = new QLabel("CF | SEC EDGAR FILINGS (Double-click to open)", this);
    m_header->setStyleSheet("color: #FF9900; font-weight: bold;");

    m_table = new QTableWidget(0, 4, this);
    m_table->setHorizontalHeaderLabels({"FORM", "FILING DATE", "REPORT DATE", "DOCUMENT"});
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);

    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row >= 0 && row < static_cast<int>(m_items.size()) && !m_items[row].url.empty()) {
            QDesktopServices::openUrl(QUrl(QString::fromStdString(m_items[row].url)));
        }
    });

    layout->addWidget(m_header);
    layout->addWidget(m_table, 1);
}

void FilingsWidget::setFilings(const std::string& symbol, const std::vector<ft::domain::FilingItem>& items) {
    m_items = items;
    m_header->setText(QString("CF | SEC EDGAR — %1 (%2 filings, double-click to open)")
                          .arg(QString::fromStdString(symbol))
                          .arg(items.size()));
    m_table->setRowCount(static_cast<int>(items.size()));
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        auto* formItem = new QTableWidgetItem(QString::fromStdString(items[i].form));
        formItem->setForeground(ThemeColors::Amber);
        m_table->setItem(i, 0, formItem);
        m_table->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(items[i].filingDate)));
        m_table->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(items[i].reportDate)));
        m_table->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(items[i].primaryDocument)));
    }
}

DebugLogWidget::DebugLogWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    m_logView = new QPlainTextEdit(this);
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(1000);
    layout->addWidget(m_logView);
}

void DebugLogWidget::appendEntry(const ft::domain::LogEntry& entry) {
    m_logView->appendPlainText(QString::fromStdString(ft::domain::Logger::formatEntry(entry)));
}

} // namespace ft::ui
