#pragma once

#include "ft/domain/Logger.h"
#include "ft/domain/MarketModels.h"
#include <QWidget>
#include <unordered_map>
#include <vector>

class QLabel;
class QListWidget;
class QPlainTextEdit;
class QTableWidget;

namespace ft::ui {

class OverviewWidget : public QWidget {
    Q_OBJECT
public:
    explicit OverviewWidget(QWidget* parent = nullptr);
    void upsertQuote(const ft::domain::Quote& quote);

signals:
    void symbolActivated(const QString& symbol);

private:
    QTableWidget* m_table = nullptr;
    std::unordered_map<std::string, int> m_symbolRow;
    std::unordered_map<std::string, double> m_lastPrices;
};

class DescriptionWidget : public QWidget {
    Q_OBJECT
public:
    explicit DescriptionWidget(QWidget* parent = nullptr);
    void setDescription(const ft::domain::SecurityDescription& desc);

private:
    QLabel* m_title = nullptr;
    QTableWidget* m_kvTable = nullptr;
    QPlainTextEdit* m_summary = nullptr;
};

class MacroWidget : public QWidget {
    Q_OBJECT
public:
    explicit MacroWidget(QWidget* parent = nullptr);
    void setIndicators(const std::vector<ft::domain::MacroIndicator>& items);

private:
    QTableWidget* m_table = nullptr;
};

class NewsWidget : public QWidget {
    Q_OBJECT
public:
    explicit NewsWidget(QWidget* parent = nullptr);
    void setNews(const std::string& symbol, const std::vector<ft::domain::NewsItem>& items);

private:
    QLabel* m_header = nullptr;
    QListWidget* m_list = nullptr;
    std::vector<ft::domain::NewsItem> m_items;
};

class FilingsWidget : public QWidget {
    Q_OBJECT
public:
    explicit FilingsWidget(QWidget* parent = nullptr);
    void setFilings(const std::string& symbol, const std::vector<ft::domain::FilingItem>& items);

private:
    QLabel* m_header = nullptr;
    QTableWidget* m_table = nullptr;
    std::vector<ft::domain::FilingItem> m_items;
};

class DebugLogWidget : public QWidget {
    Q_OBJECT
public:
    explicit DebugLogWidget(QWidget* parent = nullptr);
    void appendEntry(const ft::domain::LogEntry& entry);

private:
    QPlainTextEdit* m_logView = nullptr;
};

} // namespace ft::ui
