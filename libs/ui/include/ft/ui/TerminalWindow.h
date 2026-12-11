#pragma once

#include "ft/domain/Command.h"
#include "ft/domain/Logger.h"
#include "ft/domain/MarketModels.h"
#include <QMainWindow>
#include <map>
#include <vector>

class QDockWidget;
class QLabel;

namespace ft::ui {

class BacktestWidget;
class ChartWidget;
class CommandBar;
class DebugLogWidget;
class DescriptionWidget;
class FilingsWidget;
class MacroWidget;
class NewsWidget;
class OverviewWidget;
class WatchlistWidget;

// B + A Hybrid Terminal Window:
// - Up to 4 independent TerminalWindow instances (Bloomberg 4-Panel Windows)
// - Inside each window: fully dockable, splittable, tabbable, floatable QDockWidgets
class TerminalWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit TerminalWindow(int windowId, QWidget* parent = nullptr);
    ~TerminalWindow() override;

    int windowId() const { return m_windowId; }
    std::string activeSymbol() const { return m_activeSymbol; }
    void setActiveSymbol(const std::string& symbol);

    void setStatus(const QString& text, bool isError = false);
    void setLiveState(bool liveEnabled, bool wsConnected);
    void focusPanel(ft::domain::FunctionCode fn);
    void showHelpDialog();

    // Data update slots called by Layer 4 (AppController)
    void displayPriceSeries(const ft::domain::PriceSeries& series);
    void updateLiveCandle(const std::string& symbol, const ft::domain::Candle& candle);
    void applyLiveEquityTick(const std::string& symbol, double price, std::int64_t timestampSec,
                             ft::domain::MarketSession session);
    void displayDescription(const ft::domain::SecurityDescription& desc, bool bringToFront = true);
    void displayOverviewQuote(const ft::domain::Quote& quote);
    void displayWatchlistQuote(const ft::domain::Quote& quote);
    void addWatchlistSymbol(const std::string& normalizedSymbol);
    std::vector<std::string> watchlistSymbols() const;
    void displayMacroIndicators(const std::vector<ft::domain::MacroIndicator>& items);
    void displayNews(const std::string& symbol, const std::vector<ft::domain::NewsItem>& items);
    void displayFilings(const std::string& symbol, const std::vector<ft::domain::FilingItem>& items);
    void displaySearchResults(const std::vector<ft::domain::SymbolSearchResult>& results);
    void displayBacktestResult(const ft::domain::BacktestResult& result);
    void appendLogEntry(const ft::domain::LogEntry& entry);

    ft::domain::StrategyType selectedBacktestStrategy() const;

signals:
    void commandSubmitted(int windowId, const QString& rawCommand);
    void searchQueryChanged(int windowId, const QString& query);
    void rangeRequested(int windowId, const QString& symbol, const QString& range);
    void backtestRequested(int windowId, const QString& symbol, ft::domain::StrategyType strategy);
    void liveToggled(bool enabled);
    void watchlistSymbolAdded(int windowId, const QString& rawInput);
    void newWindowRequested();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupTopAndBottomBars();
    void setupDockWorkspace();
    void setupShortcuts();
    void applyDefaultDockLayout();
    void saveLayout();
    void restoreLayout();
    void refreshTickerTape();

    int m_windowId = 1;
    std::string m_activeSymbol = "NVDA";

    CommandBar* m_commandBar = nullptr;
    QLabel* m_tickerTape = nullptr;

    ChartWidget* m_chartWidget = nullptr;
    DescriptionWidget* m_descWidget = nullptr;
    OverviewWidget* m_overviewWidget = nullptr;
    WatchlistWidget* m_watchlistWidget = nullptr;
    BacktestWidget* m_backtestWidget = nullptr;
    MacroWidget* m_macroWidget = nullptr;
    NewsWidget* m_newsWidget = nullptr;
    FilingsWidget* m_filingsWidget = nullptr;
    DebugLogWidget* m_debugLogWidget = nullptr;

    QDockWidget* m_chartDock = nullptr;
    QDockWidget* m_descDock = nullptr;
    QDockWidget* m_overviewDock = nullptr;
    QDockWidget* m_watchlistDock = nullptr;
    QDockWidget* m_backtestDock = nullptr;
    QDockWidget* m_macroDock = nullptr;
    QDockWidget* m_newsDock = nullptr;
    QDockWidget* m_filingsDock = nullptr;
    QDockWidget* m_debugDock = nullptr;

    std::map<std::string, ft::domain::Quote> m_tapeQuotes;
};

} // namespace ft::ui
