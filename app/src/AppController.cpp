#include "AppController.h"

#include "ft/backtest/BacktestEngine.h"
#include "ft/data/MarketDataService.h"
#include "ft/domain/Command.h"
#include "ft/domain/Logger.h"
#include "ft/ui/TerminalWindow.h"

#include <QMetaObject>
#include <QTimer>

namespace ft::app {

AppController::AppController(QObject* parent)
    : QObject(parent),
      m_dataService(new ft::data::MarketDataService(this)),
      m_pollTimer(new QTimer(this)) {
    connect(m_dataService, &ft::data::MarketDataService::priceSeriesReady,
            this, &AppController::onPriceSeriesReady);
    connect(m_dataService, &ft::data::MarketDataService::descriptionReady,
            this, &AppController::onDescriptionReady);
    connect(m_dataService, &ft::data::MarketDataService::overviewQuoteReady,
            this, &AppController::onOverviewQuoteReady);
    connect(m_dataService, &ft::data::MarketDataService::watchlistQuoteReady,
            this, &AppController::onWatchlistQuoteReady);
    connect(m_dataService, &ft::data::MarketDataService::liveQuoteReceived,
            this, &AppController::onLiveQuoteReceived);
    connect(m_dataService, &ft::data::MarketDataService::liveEquityPriceReceived,
            this, &AppController::onLiveEquityPriceReceived);
    connect(m_dataService, &ft::data::MarketDataService::liveCandleReceived,
            this, &AppController::onLiveCandleReceived);
    connect(m_dataService, &ft::data::MarketDataService::streamConnectionChanged,
            this, &AppController::onStreamConnectionChanged);
    connect(m_dataService, &ft::data::MarketDataService::macroIndicatorsReady,
            this, &AppController::onMacroIndicatorsReady);
    connect(m_dataService, &ft::data::MarketDataService::newsReady,
            this, &AppController::onNewsReady);
    connect(m_dataService, &ft::data::MarketDataService::filingsReady,
            this, &AppController::onFilingsReady);
    connect(m_dataService, &ft::data::MarketDataService::symbolSearchReady,
            this, &AppController::onSymbolSearchReady);
    connect(m_dataService, &ft::data::MarketDataService::requestFailed,
            this, &AppController::onRequestFailed);

    m_pollTimer->setInterval(10000); // 10s auto-refresh for Yahoo equities/indices
    connect(m_pollTimer, &QTimer::timeout, this, &AppController::onAutoRefreshTick);

    // Mirror domain trace logs into every open window's F12 Debug Log dock
    ft::domain::Logger::addSink([this](const ft::domain::LogEntry& entry) {
        QMetaObject::invokeMethod(this, [this, entry]() {
            broadcastLog(entry);
        }, Qt::QueuedConnection);
    });
}

void AppController::start() {
    auto* win = createWindow();
    if (!win) return;

    const int id = win->windowId();
    ft::domain::Logger::log(ft::domain::LogCategory::APP, ft::domain::LogLevel::Info,
                            "Finance Terminal started (ARM64/Portable C++20 + Qt6)");

    // Bootstrap initial Bloomberg desktop panels + live real-time streams
    onCommandSubmitted(id, "NVDA GP");
    onCommandSubmitted(id, "NVDA DES");
    onCommandSubmitted(id, "WEI");
    onCommandSubmitted(id, "MON");
    onCommandSubmitted(id, "ECO");
    onCommandSubmitted(id, "TOP");

    m_dataService->subscribeEquitySymbols(win->watchlistSymbols());
    m_dataService->startLiveStreams();
    m_pollTimer->start();
    syncLiveStateToWindows();
}

ft::ui::TerminalWindow* AppController::createWindow() {
    if (m_windows.size() >= 4) {
        ft::domain::Logger::log(ft::domain::LogCategory::UI, ft::domain::LogLevel::Warn,
                                "Maximum 4 Bloomberg terminal windows reached.");
        return nullptr;
    }

    const int winId = m_nextWindowId++;
    auto* win = new ft::ui::TerminalWindow(winId);
    m_windows[winId] = win;

    connect(win, &ft::ui::TerminalWindow::commandSubmitted,
            this, &AppController::onCommandSubmitted);
    connect(win, &ft::ui::TerminalWindow::searchQueryChanged,
            this, &AppController::onSearchQueryChanged);
    connect(win, &ft::ui::TerminalWindow::rangeRequested,
            this, &AppController::onRangeRequested);
    connect(win, &ft::ui::TerminalWindow::backtestRequested,
            this, &AppController::onBacktestRequested);
    connect(win, &ft::ui::TerminalWindow::liveToggled,
            this, &AppController::onLiveToggled);
    connect(win, &ft::ui::TerminalWindow::watchlistSymbolAdded,
            this, &AppController::onWatchlistSymbolAdded);
    connect(win, &ft::ui::TerminalWindow::newWindowRequested,
            this, [this]() {
                if (auto* w = createWindow()) {
                    onCommandSubmitted(w->windowId(), "WEI");
                    onCommandSubmitted(w->windowId(), "BTC GP");
                }
            });
    connect(win, &QObject::destroyed, this, [this, winId]() {
        m_windows.erase(winId);
    });

    win->show();
    return win;
}

ft::ui::TerminalWindow* AppController::findWindow(int windowId) const {
    auto it = m_windows.find(windowId);
    return it != m_windows.end() ? it->second : nullptr;
}

void AppController::broadcastLog(const ft::domain::LogEntry& entry) {
    for (auto& [id, win] : m_windows) {
        if (win) win->appendLogEntry(entry);
    }
}

void AppController::onCommandSubmitted(int windowId, const QString& rawCommand) {
    auto* win = findWindow(windowId);
    if (!win) return;

    const auto parsed = ft::domain::CommandParser::parse(rawCommand.toStdString(), win->activeSymbol());
    ft::domain::Logger::log(
        ft::domain::LogCategory::CMD,
        parsed.isValid() ? ft::domain::LogLevel::Info : ft::domain::LogLevel::Warn,
        "[Panel " + std::to_string(windowId) + "] '" + rawCommand.toStdString() + "' -> " +
            ft::domain::CommandParser::functionToString(parsed.function) +
            (parsed.symbol.empty() ? "" : (" (" + parsed.symbol + ")")));

    if (!parsed.isValid()) {
        win->setStatus(QString::fromStdString(parsed.errorMessage), true);
        return;
    }

    if (!parsed.symbol.empty()) {
        win->setActiveSymbol(parsed.symbol);
    }

    switch (parsed.function) {
        case ft::domain::FunctionCode::GP:
            win->setStatus("LOADING GP " + QString::fromStdString(parsed.symbol) + "...");
            if (parsed.assetClass == ft::domain::AssetClass::Crypto) {
                m_dataService->subscribeCryptoCandle(parsed.symbol);
            } else {
                m_dataService->subscribeEquitySymbols({parsed.symbol});
            }
            m_dataService->requestPriceSeries(windowId, parsed.symbol, parsed.assetClass, parsed.range, false);
            break;

        case ft::domain::FunctionCode::DES:
            win->setStatus("LOADING DES " + QString::fromStdString(parsed.symbol) + "...");
            win->focusPanel(ft::domain::FunctionCode::DES);
            m_dataService->requestSecurityDescription(windowId, parsed.symbol, parsed.assetClass);
            break;

        case ft::domain::FunctionCode::BT:
            win->setStatus("RUNNING 10Y BT " + QString::fromStdString(parsed.symbol) + "...");
            m_pendingStrategy[windowId] = win->selectedBacktestStrategy();
            m_dataService->requestPriceSeries(windowId, parsed.symbol, parsed.assetClass, "10y", true);
            break;

        case ft::domain::FunctionCode::WEI:
            win->setStatus("LOADING WEI...");
            win->focusPanel(ft::domain::FunctionCode::WEI);
            m_dataService->requestMarketOverview(windowId);
            break;

        case ft::domain::FunctionCode::ECO:
            win->setStatus("LOADING ECO...");
            win->focusPanel(ft::domain::FunctionCode::ECO);
            m_dataService->requestMacroIndicators(windowId);
            break;

        case ft::domain::FunctionCode::TOP:
            win->setStatus("LOADING NEWS...");
            win->focusPanel(ft::domain::FunctionCode::TOP);
            m_dataService->requestNews(windowId, parsed.symbol);
            break;

        case ft::domain::FunctionCode::CF:
            win->setStatus("LOADING SEC EDGAR " + QString::fromStdString(parsed.symbol) + "...");
            m_dataService->requestFilings(windowId, parsed.symbol);
            break;

        case ft::domain::FunctionCode::MON:
            win->setStatus("REFRESHING PRICE WALL...");
            win->focusPanel(ft::domain::FunctionCode::MON);
            for (const auto& sym : win->watchlistSymbols()) {
                m_dataService->requestWatchlistQuote(
                    sym, ft::domain::CommandParser::detectAssetClass(sym));
            }
            break;

        case ft::domain::FunctionCode::HELP:
            win->showHelpDialog();
            break;

        case ft::domain::FunctionCode::INVALID:
            break;
    }
}

void AppController::onRangeRequested(int windowId, const QString& symbol, const QString& range) {
    const std::string sym = symbol.toStdString();
    const auto assetClass = ft::domain::CommandParser::detectAssetClass(sym);
    if (auto* win = findWindow(windowId)) {
        win->setStatus("LOADING " + symbol + " (" + range + ")...");
    }
    m_dataService->requestPriceSeries(windowId, sym, assetClass, range.toStdString(), false);
}

void AppController::onBacktestRequested(int windowId,
                                        const QString& symbol,
                                        ft::domain::StrategyType strategy) {
    const std::string sym = symbol.toStdString();
    const auto assetClass = ft::domain::CommandParser::detectAssetClass(sym);
    m_pendingStrategy[windowId] = strategy;
    if (auto* win = findWindow(windowId)) {
        win->setStatus("RUNNING 10Y BT " + symbol + "...");
    }
    m_dataService->requestPriceSeries(windowId, sym, assetClass, "10y", true);
}

void AppController::onPriceSeriesReady(int windowId,
                                       ft::domain::PriceSeries series,
                                       bool forBacktest) {
    auto* win = findWindow(windowId);
    if (!win) return;

    if (forBacktest) {
        ft::domain::BacktestConfig cfg;
        cfg.strategy = m_pendingStrategy.count(windowId)
                           ? m_pendingStrategy[windowId]
                           : win->selectedBacktestStrategy();
        cfg.feeRate = 0.0005;      // 0.05% fee
        cfg.slippageRate = 0.0005; // 0.05% slippage (0.1% total per trade)
        cfg.inSampleRatio = 0.70;

        const auto btResult = ft::backtest::BacktestEngine::run(series, cfg);
        win->displayBacktestResult(btResult);
        win->setStatus("BT READY: " + QString::fromStdString(series.symbol));
    } else {
        win->displayPriceSeries(series);
        win->setStatus("GP LIVE: " + QString::fromStdString(series.symbol));
    }
}

void AppController::onDescriptionReady(int windowId, ft::domain::SecurityDescription desc) {
    if (auto* win = findWindow(windowId)) {
        win->displayDescription(desc, false);
        if (desc.hasLatestCandle) {
            win->updateLiveCandle(desc.symbol, desc.latestCandle);
        }
        win->setStatus("LIVE: " + QString::fromStdString(desc.symbol));
    }
}

void AppController::onOverviewQuoteReady(int windowId, ft::domain::Quote quote) {
    if (auto* win = findWindow(windowId)) {
        win->displayOverviewQuote(quote);
        win->setStatus("WEI LIVE");
    }
}

void AppController::onWatchlistQuoteReady(ft::domain::Quote quote) {
    for (auto& [id, win] : m_windows) {
        if (win) win->displayWatchlistQuote(quote);
    }
}

void AppController::onWatchlistSymbolAdded(int windowId, const QString& rawInput) {
    const auto parsed = ft::domain::CommandParser::parse(rawInput.toStdString());
    if (parsed.symbol.empty()) return;
    if (auto* win = findWindow(windowId)) {
        win->addWatchlistSymbol(parsed.symbol);
        if (parsed.assetClass != ft::domain::AssetClass::Crypto) {
            m_dataService->subscribeEquitySymbols({parsed.symbol});
        }
        m_dataService->requestWatchlistQuote(parsed.symbol, parsed.assetClass);
    }
}

void AppController::onLiveQuoteReceived(ft::domain::Quote quote) {
    for (auto& [id, win] : m_windows) {
        if (win) win->displayOverviewQuote(quote);
    }
}

void AppController::onLiveEquityPriceReceived(std::string symbol, double price,
                                              std::int64_t timestampSec,
                                              ft::domain::MarketSession session) {
    for (auto& [id, win] : m_windows) {
        if (win) win->applyLiveEquityTick(symbol, price, timestampSec, session);
    }
}

void AppController::onLiveCandleReceived(std::string symbol, ft::domain::Candle candle) {
    for (auto& [id, win] : m_windows) {
        if (win) win->updateLiveCandle(symbol, candle);
    }
}

void AppController::onStreamConnectionChanged(bool connected) {
    m_wsConnected = connected;
    syncLiveStateToWindows();
}

void AppController::onLiveToggled(bool enabled) {
    m_liveEnabled = enabled;
    if (m_liveEnabled) {
        ft::domain::Logger::log(ft::domain::LogCategory::APP, ft::domain::LogLevel::Info,
                                "Live streaming & 10s auto-refresh RESUMED");
        m_dataService->startLiveStreams();
        m_pollTimer->start();
    } else {
        ft::domain::Logger::log(ft::domain::LogCategory::APP, ft::domain::LogLevel::Info,
                                "Live streaming & auto-refresh PAUSED");
        m_dataService->stopLiveStreams();
        m_pollTimer->stop();
    }
    syncLiveStateToWindows();
}

void AppController::onAutoRefreshTick() {
    if (!m_liveEnabled || m_windows.empty()) return;
    ++m_pollTickCount;
    const bool refreshNews = (m_pollTickCount % 3 == 0); // FinancialJuice breaking wire every 30s

    for (auto& [id, win] : m_windows) {
        if (!win) continue;
        m_dataService->requestMarketOverview(id);
        const std::string sym = win->activeSymbol();
        if (!sym.empty() &&
            ft::domain::CommandParser::detectAssetClass(sym) != ft::domain::AssetClass::Crypto) {
            m_dataService->requestSecurityDescription(id, sym,
                ft::domain::CommandParser::detectAssetClass(sym));
        }
        // Auto-refresh non-crypto watchlist tiles every 10s (crypto updates via live WSS)
        for (const auto& wSym : win->watchlistSymbols()) {
            const auto ac = ft::domain::CommandParser::detectAssetClass(wSym);
            if (ac != ft::domain::AssetClass::Crypto) {
                m_dataService->requestWatchlistQuote(wSym, ac);
            }
        }
        if (refreshNews) {
            m_dataService->requestNews(id, "");
        }
    }
}

void AppController::syncLiveStateToWindows() {
    for (auto& [id, win] : m_windows) {
        if (win) win->setLiveState(m_liveEnabled, m_wsConnected);
    }
}

void AppController::onMacroIndicatorsReady(int windowId,
                                           std::vector<ft::domain::MacroIndicator> items) {
    if (auto* win = findWindow(windowId)) {
        win->displayMacroIndicators(items);
        win->setStatus("ECO READY");
    }
}

void AppController::onNewsReady(int windowId,
                                std::string symbol,
                                std::vector<ft::domain::NewsItem> items) {
    if (auto* win = findWindow(windowId)) {
        win->displayNews(symbol, items);
        win->setStatus("NEWS READY");
    }
}

void AppController::onFilingsReady(int windowId,
                                   std::string symbol,
                                   std::vector<ft::domain::FilingItem> items) {
    if (auto* win = findWindow(windowId)) {
        win->displayFilings(symbol, items);
        win->setStatus("SEC EDGAR READY: " + QString::fromStdString(symbol));
    }
}

void AppController::onSearchQueryChanged(int windowId, const QString& query) {
    m_dataService->requestSymbolSearch(windowId, query.toStdString());
}

void AppController::onSymbolSearchReady(int windowId,
                                        std::vector<ft::domain::SymbolSearchResult> results) {
    if (auto* win = findWindow(windowId)) {
        win->displaySearchResults(results);
    }
}

void AppController::onRequestFailed(int windowId, QString context, QString errorMessage) {
    ft::domain::Logger::log(ft::domain::LogCategory::NET, ft::domain::LogLevel::Error,
                            "[" + context.toStdString() + "] " + errorMessage.toStdString());
    if (auto* win = findWindow(windowId)) {
        win->setStatus("ERR (" + context + ")", true);
    }
}

} // namespace ft::app
