#pragma once

#include "ft/domain/MarketModels.h"
#include <QStringList>
#include <QWidget>
#include <vector>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTimer;

namespace ft::ui {

class CommandBar : public QWidget {
    Q_OBJECT
public:
    explicit CommandBar(int windowId, QWidget* parent = nullptr);

    void focusInput();
    void setStatus(const QString& text, bool isError = false);
    void setLiveState(bool liveEnabled, bool wsConnected);
    void showSearchResults(const std::vector<ft::domain::SymbolSearchResult>& results);

signals:
    void commandSubmitted(const QString& rawCommand);
    void searchQueryChanged(const QString& query);
    void liveToggled(bool enabled);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void handleSubmit();
    void updateClock();

private:
    int m_windowId = 1;
    QLabel* m_panelBadge = nullptr;
    QLineEdit* m_input = nullptr;
    QListWidget* m_searchPopup = nullptr;
    QPushButton* m_goButton = nullptr;
    QPushButton* m_liveButton = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_clockLabel = nullptr;
    QTimer* m_clockTimer = nullptr;
    QTimer* m_searchDebounce = nullptr;
    QStringList m_history;
    int m_historyIndex = -1;
    bool m_liveEnabled = true;
};

} // namespace ft::ui
