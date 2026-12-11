#pragma once

#include "ft/domain/Command.h"
#include "ft/domain/Logger.h"
#include "ft/domain/MarketModels.h"
#include <QObject>
#include <map>
#include <vector>

class QTimer;

namespace ft::data {
class MarketDataService;
}

namespace ft::ui {
class TerminalWindow;
}

namespace ft::app {

// Layer 4 Composition Root:
// The ONLY class that wires ft_ui <-> ft_data <-> ft_backtest.
class AppController : public QObject {
    Q_OBJECT
public:
    explicit AppController(QObject* parent = nullptr);

    void start();
    ft::ui::TerminalWindow* createWindow();

private slots:
    void onCommandSubmitted(int windowId, const QString& rawCommand);
    void onSearchQueryChanged(int windowId, const QString& query);
    void onSymbolSearchReady(int windowId, std::vector<ft::domain::SymbolSearchResult> results);
    void onRangeRequested(int windowId, const QString& symbol, const QString& range);
    void onBacktestRequested(int windowId, const QString& symbol, ft::domain::StrategyType strategy);
    void onPriceSeriesReady(int windowId, ft::domain::PriceSeries series, bool forBacktest);
    void onDescriptionReady(int windowId, ft::domain::SecurityDescription desc);
    void onOverviewQuoteReady(int windowId, ft::domain::Quote quote);
    void onWatchlistQuoteReady(ft::domain::Quote quote);
    void onWatchlistSymbolAdded(int windowId, const QString& rawInput);
    void onLiveQuoteReceived(ft::domain::Quote quote);
    void onLiveEquityPriceReceived(std::string symbol, double price, std::int64_t timestampSec,
                                   ft::domain::MarketSession session);
    void onLiveCandleReceived(std::string symbol, ft::domain::Candle candle);
    void onStreamConnectionChanged(bool connected);
    void onLiveToggled(bool enabled);
    void onAutoRefreshTick();
    void onMacroIndicatorsReady(int windowId, std::vector<ft::domain::MacroIndicator> items);
    void onNewsReady(int windowId, std::string symbol, std::vector<ft::domain::NewsItem> items);
    void onFilingsReady(int windowId, std::string symbol, std::vector<ft::domain::FilingItem> items);
    void onRequestFailed(int windowId, QString context, QString errorMessage);

private:
    ft::ui::TerminalWindow* findWindow(int windowId) const;
    void broadcastLog(const ft::domain::LogEntry& entry);
    void syncLiveStateToWindows();

    ft::data::MarketDataService* m_dataService = nullptr;
    QTimer* m_pollTimer = nullptr;
    std::map<int, ft::ui::TerminalWindow*> m_windows;
    std::map<int, ft::domain::StrategyType> m_pendingStrategy;
    int m_nextWindowId = 1;
    int m_pollTickCount = 0;
    bool m_liveEnabled = true;
    bool m_wsConnected = false;
};

} // namespace ft::app
