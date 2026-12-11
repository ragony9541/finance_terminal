#include "ft/ui/TerminalWindow.h"
#include "ft/ui/BacktestWidget.h"
#include "ft/ui/ChartWidget.h"
#include "ft/ui/CommandBar.h"
#include "ft/ui/Panels.h"
#include "ft/ui/WatchlistWidget.h"

#include <QCloseEvent>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QToolBar>
#include <QVBoxLayout>

namespace ft::ui {

TerminalWindow::TerminalWindow(int windowId, QWidget* parent)
    : QMainWindow(parent), m_windowId(windowId) {
    setWindowTitle(QString("FINANCE TERMINAL [PANEL %1] — C++20 / Qt6").arg(m_windowId));
    resize(1440, 860);

    // Enable full Bloomberg-style nested docking, tabbing, and floating
    setDockNestingEnabled(true);
    setDockOptions(QMainWindow::AllowNestedDocks |
                   QMainWindow::AllowTabbedDocks |
                   QMainWindow::AnimatedDocks);

    // Thin placeholder central widget so docks occupy 100% of the workspace
    auto* emptyCentral = new QWidget(this);
    emptyCentral->setFixedSize(0, 0);
    setCentralWidget(emptyCentral);

    setupTopAndBottomBars();
    setupDockWorkspace();
    setupShortcuts();
    applyDefaultDockLayout();
    restoreLayout();
}

TerminalWindow::~TerminalWindow() = default;

void TerminalWindow::setupTopAndBottomBars() {
    auto* topBar = new QToolBar("CommandBar", this);
    topBar->setObjectName("TopCommandToolBar");
    topBar->setMovable(false);
    topBar->setFloatable(false);

    auto* topContainer = new QWidget(this);
    auto* topLayout = new QVBoxLayout(topContainer);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(0);

    m_commandBar = new CommandBar(m_windowId, this);
    m_tickerTape = new QLabel(" WEI TAPE: Loading live indices & crypto...", this);
    m_tickerTape->setStyleSheet(
        "background-color: #0D1016; color: #FF9900; border-top: 1px solid #2A2E35; "
        "border-bottom: 1px solid #FF9900; padding: 3px 8px; font-weight: bold;");

    topLayout->addWidget(m_commandBar);
    topLayout->addWidget(m_tickerTape);
    topBar->addWidget(topContainer);
    addToolBar(Qt::TopToolBarArea, topBar);

    connect(m_commandBar, &CommandBar::commandSubmitted, this, [this](const QString& cmd) {
        emit commandSubmitted(m_windowId, cmd);
    });
    connect(m_commandBar, &CommandBar::searchQueryChanged, this, [this](const QString& q) {
        emit searchQueryChanged(m_windowId, q);
    });
    connect(m_commandBar, &CommandBar::liveToggled, this, &TerminalWindow::liveToggled);

    // Bottom Bloomberg Function Key Bar
    auto* fnBar = new QToolBar("FunctionKeys", this);
    fnBar->setObjectName("BottomFunctionBar");
    fnBar->setMovable(false);
    fnBar->setFloatable(false);

    auto addFnBtn = [&](const QString& label, auto callback) {
        auto* btn = new QPushButton(label, this);
        connect(btn, &QPushButton::clicked, this, callback);
        fnBar->addWidget(btn);
    };

    addFnBtn("F1 HELP", [this]() { showHelpDialog(); });
    addFnBtn("F2 WEI",  [this]() { emit commandSubmitted(m_windowId, "WEI"); });
    addFnBtn("F3 GP",   [this]() { emit commandSubmitted(m_windowId, QString::fromStdString(m_activeSymbol) + " GP"); });
    addFnBtn("F4 DES",  [this]() { emit commandSubmitted(m_windowId, QString::fromStdString(m_activeSymbol) + " DES"); });
    addFnBtn("F5 BT",   [this]() { emit commandSubmitted(m_windowId, QString::fromStdString(m_activeSymbol) + " BT"); });
    addFnBtn("F6 ECO",  [this]() { emit commandSubmitted(m_windowId, "ECO"); });
    addFnBtn("F7 TOP",  [this]() { emit commandSubmitted(m_windowId, "TOP"); });
    addFnBtn("F8 +WIN", [this]() { emit newWindowRequested(); });
    addFnBtn("F9 MON",  [this]() { emit commandSubmitted(m_windowId, "MON"); });
    addFnBtn("F12 LOG", [this]() {
        m_debugDock->setVisible(!m_debugDock->isVisible());
        if (m_debugDock->isVisible()) m_debugDock->raise();
    });
    addFnBtn("RESET DOCKS", [this]() { applyDefaultDockLayout(); });

    addToolBar(Qt::BottomToolBarArea, fnBar);
}

void TerminalWindow::setupDockWorkspace() {
    auto makeDock = [&](const QString& title, const QString& objName, QWidget* content) {
        auto* dock = new QDockWidget(title, this);
        dock->setObjectName(objName);
        dock->setWidget(content);
        dock->setFeatures(QDockWidget::DockWidgetMovable |
                          QDockWidget::DockWidgetFloatable |
                          QDockWidget::DockWidgetClosable);
        return dock;
    };

    m_chartWidget = new ChartWidget(this);
    m_descWidget = new DescriptionWidget(this);
    m_overviewWidget = new OverviewWidget(this);
    m_watchlistWidget = new WatchlistWidget(this);
    m_backtestWidget = new BacktestWidget(this);
    m_macroWidget = new MacroWidget(this);
    m_newsWidget = new NewsWidget(this);
    m_filingsWidget = new FilingsWidget(this);
    m_debugLogWidget = new DebugLogWidget(this);

    m_chartDock     = makeDock("GP — CHART (CANDLE + QUANT OVERLAYS)", "DockGP", m_chartWidget);
    m_descDock      = makeDock("DES — SECURITY DESCRIPTION", "DockDES", m_descWidget);
    m_overviewDock  = makeDock("WEI — WORLD MARKETS & CRYPTO", "DockWEI", m_overviewWidget);
    m_watchlistDock = makeDock("MON — PRICE WALL (MULTI-TICKER)", "DockMON", m_watchlistWidget);
    m_backtestDock  = makeDock("BT — 10Y BACKTEST (70/30 OOS)", "DockBT", m_backtestWidget);
    m_macroDock    = makeDock("ECO — MACRO & RATES", "DockECO", m_macroWidget);
    m_newsDock     = makeDock("TOP / N — MARKET NEWS", "DockNEWS", m_newsWidget);
    m_filingsDock  = makeDock("CF — SEC EDGAR FILINGS", "DockCF", m_filingsWidget);
    m_debugDock    = makeDock("F12 — DEBUG TRACE LOG", "DockLOG", m_debugLogWidget);

    connect(m_chartWidget, &ChartWidget::rangeRequested, this,
            [this](const QString& sym, const QString& range) {
                emit rangeRequested(m_windowId, sym, range);
            });
    connect(m_backtestWidget, &BacktestWidget::runBacktestRequested, this,
            [this](const QString& sym, ft::domain::StrategyType strategy) {
                emit backtestRequested(m_windowId, sym, strategy);
            });
    connect(m_overviewWidget, &OverviewWidget::symbolActivated, this,
            [this](const QString& sym) {
                emit commandSubmitted(m_windowId, sym + " GP");
            });
    connect(m_watchlistWidget, &WatchlistWidget::symbolActivated, this,
            [this](const QString& sym) {
                emit commandSubmitted(m_windowId, sym + " GP");
            });
    connect(m_watchlistWidget, &WatchlistWidget::symbolAdded, this,
            [this](const QString& raw) {
                emit watchlistSymbolAdded(m_windowId, raw);
            });
}

void TerminalWindow::applyDefaultDockLayout() {
    for (auto* d : {m_chartDock, m_descDock, m_overviewDock, m_watchlistDock,
                    m_backtestDock, m_macroDock, m_newsDock, m_filingsDock, m_debugDock}) {
        d->setFloating(false);
        d->show();
    }

    // 4-quadrant Bloomberg workspace with tabbed secondary views
    addDockWidget(Qt::LeftDockWidgetArea, m_chartDock);
    addDockWidget(Qt::RightDockWidgetArea, m_descDock);
    splitDockWidget(m_chartDock, m_overviewDock, Qt::Vertical);
    splitDockWidget(m_descDock, m_newsDock, Qt::Vertical);

    tabifyDockWidget(m_chartDock, m_backtestDock);
    tabifyDockWidget(m_overviewDock, m_watchlistDock);
    tabifyDockWidget(m_overviewDock, m_macroDock);
    tabifyDockWidget(m_descDock, m_filingsDock);
    tabifyDockWidget(m_newsDock, m_debugDock);

    m_chartDock->raise();
    m_watchlistDock->raise();
    m_descDock->raise();
    m_newsDock->raise();
}

void TerminalWindow::setupShortcuts() {
    auto bindKey = [&](const QKeySequence& seq, auto fn) {
        auto* sc = new QShortcut(seq, this);
        connect(sc, &QShortcut::activated, this, fn);
    };

    bindKey(QKeySequence("Ctrl+K"), [this]() { m_commandBar->focusInput(); });
    bindKey(QKeySequence("F1"),  [this]() { showHelpDialog(); });
    bindKey(QKeySequence("F2"),  [this]() { emit commandSubmitted(m_windowId, "WEI"); });
    bindKey(QKeySequence("F3"),  [this]() { emit commandSubmitted(m_windowId, QString::fromStdString(m_activeSymbol) + " GP"); });
    bindKey(QKeySequence("F4"),  [this]() { emit commandSubmitted(m_windowId, QString::fromStdString(m_activeSymbol) + " DES"); });
    bindKey(QKeySequence("F5"),  [this]() { emit commandSubmitted(m_windowId, QString::fromStdString(m_activeSymbol) + " BT"); });
    bindKey(QKeySequence("F6"),  [this]() { emit commandSubmitted(m_windowId, "ECO"); });
    bindKey(QKeySequence("F7"),  [this]() { emit commandSubmitted(m_windowId, "TOP"); });
    bindKey(QKeySequence("F8"),  [this]() { emit newWindowRequested(); });
    bindKey(QKeySequence("F9"),  [this]() { emit commandSubmitted(m_windowId, "MON"); });
    bindKey(QKeySequence("Ctrl+N"), [this]() { emit newWindowRequested(); });
    bindKey(QKeySequence("F12"), [this]() {
        m_debugDock->show();
        m_debugDock->raise();
    });
}

void TerminalWindow::setActiveSymbol(const std::string& symbol) {
    if (!symbol.empty()) {
        m_activeSymbol = symbol;
        m_backtestWidget->setSymbol(symbol);
    }
}

void TerminalWindow::setStatus(const QString& text, bool isError) {
    m_commandBar->setStatus(text, isError);
}

void TerminalWindow::setLiveState(bool liveEnabled, bool wsConnected) {
    m_commandBar->setLiveState(liveEnabled, wsConnected);
}

void TerminalWindow::focusPanel(ft::domain::FunctionCode fn) {
    QDockWidget* target = nullptr;
    switch (fn) {
        case ft::domain::FunctionCode::GP:  target = m_chartDock; break;
        case ft::domain::FunctionCode::DES: target = m_descDock; break;
        case ft::domain::FunctionCode::BT:  target = m_backtestDock; break;
        case ft::domain::FunctionCode::WEI: target = m_overviewDock; break;
        case ft::domain::FunctionCode::ECO: target = m_macroDock; break;
        case ft::domain::FunctionCode::TOP: target = m_newsDock; break;
        case ft::domain::FunctionCode::CF:  target = m_filingsDock; break;
        case ft::domain::FunctionCode::MON: target = m_watchlistDock; break;
        default: break;
    }
    if (target) {
        target->show();
        target->raise();
    }
}

void TerminalWindow::showHelpDialog() {
    QMessageBox::information(
        this,
        "Finance Terminal — Command Reference",
        "COMMANDS (<TICKER> <FUNCTION> <Enter>):\n"
        "  NVDA GP [1M|6M|1Y|5Y|10Y]  Daily candles + 50/200 SMA\n"
        "  005930.KS GP / 삼성전자 GP  Korean stocks (KRX via Yahoo)\n"
        "  BTC GP / ETH GP            Live Crypto (Binance)\n"
        "  NVDA DES                   Security Description & 52W Range\n"
        "  NVDA BT                    10Y Backtest (0.1% fee+slip, 70/30 OOS)\n"
        "  NVDA CF                    SEC EDGAR Filings (10-K/10-Q/8-K)\n"
        "  NVDA N  /  TOP             Security or Global News\n"
        "  WEI                        World Equity Indices & Crypto\n"
        "  ECO                        Macro Indicators (FRED / Live Rates)\n\n"
        "SHORTCUTS:\n"
        "  Ctrl+K : Focus Command Bar  |  Ctrl+N / F8 : New Terminal Window (up to 4)\n"
        "  F1..F7 : Quick Panels       |  F12 : Debug Trace Log\n"
        "  Drag any dock title bar to split, tab, or float into a separate window.");
}

void TerminalWindow::displayPriceSeries(const ft::domain::PriceSeries& series) {
    setActiveSymbol(series.symbol);
    m_chartWidget->setPriceSeries(series);
    m_chartDock->show();
    m_chartDock->raise();
}

void TerminalWindow::updateLiveCandle(const std::string& symbol, const ft::domain::Candle& candle) {
    m_chartWidget->updateLiveCandle(symbol, candle);
}

void TerminalWindow::applyLiveEquityTick(const std::string& symbol, double price,
                                         std::int64_t timestampSec,
                                         ft::domain::MarketSession session) {
    m_chartWidget->applyLivePriceTick(symbol, price, timestampSec, session);
}

void TerminalWindow::displayDescription(const ft::domain::SecurityDescription& desc, bool bringToFront) {
    m_descWidget->setDescription(desc);
    if (bringToFront) {
        m_descDock->show();
        m_descDock->raise();
    }
}

void TerminalWindow::displayOverviewQuote(const ft::domain::Quote& quote) {
    m_overviewWidget->upsertQuote(quote);
    m_watchlistWidget->updateQuote(quote);
    m_tapeQuotes[quote.symbol] = quote;
    refreshTickerTape();
}

void TerminalWindow::displayWatchlistQuote(const ft::domain::Quote& quote) {
    m_watchlistWidget->updateQuote(quote);
}

void TerminalWindow::addWatchlistSymbol(const std::string& normalizedSymbol) {
    m_watchlistWidget->addSymbol(normalizedSymbol);
}

std::vector<std::string> TerminalWindow::watchlistSymbols() const {
    return m_watchlistWidget->symbols();
}

void TerminalWindow::displayMacroIndicators(const std::vector<ft::domain::MacroIndicator>& items) {
    m_macroWidget->setIndicators(items);
}

void TerminalWindow::displayNews(const std::string& symbol, const std::vector<ft::domain::NewsItem>& items) {
    m_newsWidget->setNews(symbol, items);
}

void TerminalWindow::displayFilings(const std::string& symbol, const std::vector<ft::domain::FilingItem>& items) {
    m_filingsWidget->setFilings(symbol, items);
    m_filingsDock->show();
    m_filingsDock->raise();
}

void TerminalWindow::displaySearchResults(const std::vector<ft::domain::SymbolSearchResult>& results) {
    m_commandBar->showSearchResults(results);
}

void TerminalWindow::displayBacktestResult(const ft::domain::BacktestResult& result) {
    m_backtestWidget->setResult(result);
    m_backtestDock->show();
    m_backtestDock->raise();
}

void TerminalWindow::appendLogEntry(const ft::domain::LogEntry& entry) {
    m_debugLogWidget->appendEntry(entry);
}

ft::domain::StrategyType TerminalWindow::selectedBacktestStrategy() const {
    return m_backtestWidget->selectedStrategy();
}

void TerminalWindow::refreshTickerTape() {
    static const std::vector<std::string> kTapeOrder = {
        "^GSPC", "^IXIC", "^KS11", "KRW=X", "^TNX", "BTCUSDT", "ETHUSDT"
    };
    QStringList parts;
    for (const auto& sym : kTapeOrder) {
        auto it = m_tapeQuotes.find(sym);
        if (it == m_tapeQuotes.end()) continue;
        const auto& q = it->second;
        parts << QString("%1 %2 (%3%4%)")
                     .arg(QString::fromStdString(q.name))
                     .arg(q.price, 0, 'f', q.price >= 1000.0 ? 0 : 2)
                     .arg(q.changePct >= 0 ? "+" : "")
                     .arg(q.changePct, 0, 'f', 2);
    }
    if (!parts.isEmpty()) {
        m_tickerTape->setText(" " + parts.join("  |  "));
    }
}

void TerminalWindow::saveLayout() {
    QSettings settings("FinanceTerminal", "Desktop");
    const QString prefix = QString("window_%1/").arg(m_windowId);
    settings.setValue(prefix + "geometry", saveGeometry());
    settings.setValue(prefix + "state", saveState());
}

void TerminalWindow::restoreLayout() {
    QSettings settings("FinanceTerminal", "Desktop");
    const QString prefix = QString("window_%1/").arg(m_windowId);
    if (settings.contains(prefix + "geometry")) {
        restoreGeometry(settings.value(prefix + "geometry").toByteArray());
    }
    if (settings.contains(prefix + "state")) {
        restoreState(settings.value(prefix + "state").toByteArray());
    }
}

void TerminalWindow::closeEvent(QCloseEvent* event) {
    saveLayout();
    QMainWindow::closeEvent(event);
}

} // namespace ft::ui
