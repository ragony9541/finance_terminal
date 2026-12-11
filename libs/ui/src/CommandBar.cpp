#include "ft/ui/CommandBar.h"

#include <QDateTime>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTimer>
#include <algorithm>

namespace ft::ui {

CommandBar::CommandBar(int windowId, QWidget* parent)
    : QWidget(parent), m_windowId(windowId) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(6);

    m_panelBadge = new QLabel(QString("[%1-FT>]").arg(m_windowId), this);
    m_panelBadge->setStyleSheet("color: #000000; background-color: #FF9900; padding: 4px 8px; font-weight: bold;");

    m_input = new QLineEdit(this);
    m_input->setPlaceholderText("기업명 또는 티커 입력 (예: nvidia, palantir, 삼성전자, NVDA GP 1D, BTC GP, WEI, MON)");
    m_input->installEventFilter(this);

    // Live company-name search dropdown popup
    m_searchPopup = new QListWidget(this);
    m_searchPopup->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
    m_searchPopup->setFocusPolicy(Qt::NoFocus);
    m_searchPopup->setStyleSheet(
        "QListWidget { background-color: #0B0E14; color: #F2F2F2; border: 1px solid #FF9900; }"
        "QListWidget::item { padding: 5px 8px; }"
        "QListWidget::item:selected, QListWidget::item:hover { background-color: #2B210E; color: #FFB733; }");
    m_searchPopup->hide();

    connect(m_searchPopup, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        const QString sym = item->data(Qt::UserRole).toString();
        m_searchPopup->hide();
        if (!sym.isEmpty()) {
            m_input->setText(sym + " GP");
            handleSubmit();
        }
    });

    m_searchDebounce = new QTimer(this);
    m_searchDebounce->setSingleShot(true);
    m_searchDebounce->setInterval(260);
    connect(m_searchDebounce, &QTimer::timeout, this, [this]() {
        const QString txt = m_input->text().trimmed();
        if (txt.size() >= 2 && !txt.contains(' ')) {
            emit searchQueryChanged(txt);
        } else {
            m_searchPopup->hide();
        }
    });
    connect(m_input, &QLineEdit::textEdited, this, [this](const QString& txt) {
        if (txt.trimmed().size() < 2 || txt.contains(' ')) {
            m_searchPopup->hide();
            m_searchDebounce->stop();
        } else {
            m_searchDebounce->start();
        }
    });

    m_goButton = new QPushButton("GO", this);
    m_goButton->setStyleSheet("background-color: #008040; color: #FFFFFF; border: 1px solid #00D26A; padding: 4px 12px;");

    m_liveButton = new QPushButton("LIVE ●", this);
    m_liveButton->setToolTip("Toggle real-time streaming & auto-refresh");
    m_liveButton->setStyleSheet("background-color: #0D2618; color: #00D26A; border: 1px solid #00D26A; padding: 4px 10px;");
    connect(m_liveButton, &QPushButton::clicked, this, [this]() {
        m_liveEnabled = !m_liveEnabled;
        emit liveToggled(m_liveEnabled);
    });

    m_statusLabel = new QLabel("READY", this);
    m_statusLabel->setStyleSheet("color: #00D26A; padding: 0 8px;");

    m_clockLabel = new QLabel(this);
    m_clockLabel->setStyleSheet("color: #FF9900; font-weight: bold; padding: 0 4px;");

    layout->addWidget(m_panelBadge);
    layout->addWidget(m_input, 1);
    layout->addWidget(m_goButton);
    layout->addWidget(m_liveButton);
    layout->addWidget(m_statusLabel);
    layout->addWidget(m_clockLabel);

    connect(m_input, &QLineEdit::returnPressed, this, &CommandBar::handleSubmit);
    connect(m_goButton, &QPushButton::clicked, this, &CommandBar::handleSubmit);

    m_clockTimer = new QTimer(this);
    connect(m_clockTimer, &QTimer::timeout, this, &CommandBar::updateClock);
    m_clockTimer->start(1000);
    updateClock();
}

void CommandBar::focusInput() {
    m_input->setFocus();
    m_input->selectAll();
}

void CommandBar::setStatus(const QString& text, bool isError) {
    m_statusLabel->setText(text);
    m_statusLabel->setStyleSheet(isError ? "color: #FF3B30; padding: 0 8px; font-weight: bold;"
                                         : "color: #00D26A; padding: 0 8px;");
}

void CommandBar::setLiveState(bool liveEnabled, bool wsConnected) {
    m_liveEnabled = liveEnabled;
    if (!liveEnabled) {
        m_liveButton->setText("PAUSED ○");
        m_liveButton->setStyleSheet("background-color: #1F1F1F; color: #8A93A2; border: 1px solid #444; padding: 4px 10px;");
    } else if (wsConnected) {
        m_liveButton->setText("LIVE ● WS");
        m_liveButton->setStyleSheet("background-color: #0D2618; color: #00D26A; border: 1px solid #00D26A; padding: 4px 10px;");
    } else {
        m_liveButton->setText("LIVE ● POLL");
        m_liveButton->setStyleSheet("background-color: #2B210E; color: #FF9900; border: 1px solid #FF9900; padding: 4px 10px;");
    }
}

void CommandBar::showSearchResults(const std::vector<ft::domain::SymbolSearchResult>& results) {
    if (results.empty() || !m_input->hasFocus()) {
        m_searchPopup->hide();
        return;
    }

    m_searchPopup->clear();
    for (const auto& r : results) {
        const QString label = QString("%1   |   %2   [%3 · %4]")
                                  .arg(QString::fromStdString(r.symbol), -10)
                                  .arg(QString::fromStdString(r.name))
                                  .arg(QString::fromStdString(r.exchange))
                                  .arg(QString::fromStdString(r.type));
        auto* item = new QListWidgetItem(label, m_searchPopup);
        item->setData(Qt::UserRole, QString::fromStdString(r.symbol));
    }

    const int visibleRows = std::min<int>(8, static_cast<int>(results.size()));
    m_searchPopup->setFixedWidth(std::max(460, m_input->width()));
    m_searchPopup->setFixedHeight(visibleRows * 28 + 6);
    m_searchPopup->move(m_input->mapToGlobal(QPoint(0, m_input->height() + 1)));
    m_searchPopup->show();
}

void CommandBar::handleSubmit() {
    m_searchPopup->hide();
    const QString cmd = m_input->text().trimmed();
    if (cmd.isEmpty()) return;
    if (m_history.isEmpty() || m_history.back() != cmd) {
        m_history.append(cmd);
    }
    m_historyIndex = m_history.size();
    emit commandSubmitted(cmd);
}

void CommandBar::updateClock() {
    m_clockLabel->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
}

bool CommandBar::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_input && event->type() == QEvent::FocusOut) {
        QTimer::singleShot(150, m_searchPopup, &QWidget::hide);
    }
    if (watched == m_input && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        if (m_searchPopup->isVisible()) {
            if (keyEvent->key() == Qt::Key_Escape) {
                m_searchPopup->hide();
                return true;
            }
            if (keyEvent->key() == Qt::Key_Down) {
                const int next = std::min(m_searchPopup->count() - 1, m_searchPopup->currentRow() + 1);
                m_searchPopup->setCurrentRow(next);
                return true;
            }
            if (keyEvent->key() == Qt::Key_Up) {
                const int prev = std::max(0, m_searchPopup->currentRow() - 1);
                m_searchPopup->setCurrentRow(prev);
                return true;
            }
            if ((keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) &&
                m_searchPopup->currentRow() >= 0) {
                if (auto* item = m_searchPopup->currentItem()) {
                    const QString sym = item->data(Qt::UserRole).toString();
                    m_searchPopup->hide();
                    if (!sym.isEmpty()) {
                        m_input->setText(sym + " GP");
                        handleSubmit();
                        return true;
                    }
                }
            }
        }
        if (keyEvent->key() == Qt::Key_Up && !m_history.isEmpty()) {
            m_historyIndex = qMax(0, m_historyIndex - 1);
            m_input->setText(m_history[m_historyIndex]);
            return true;
        }
        if (keyEvent->key() == Qt::Key_Down && !m_history.isEmpty()) {
            m_historyIndex = qMin(m_history.size(), m_historyIndex + 1);
            m_input->setText(m_historyIndex < m_history.size() ? m_history[m_historyIndex] : QString());
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace ft::ui
