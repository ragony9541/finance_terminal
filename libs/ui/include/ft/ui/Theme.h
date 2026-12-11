#pragma once

#include <QColor>
#include <QString>

namespace ft::ui {

struct ThemeColors {
    static inline const QColor Background     = QColor("#000000");
    static inline const QColor PanelBg        = QColor("#0A0C0F");
    static inline const QColor Border         = QColor("#2A2E35");
    static inline const QColor Amber          = QColor("#FF9900");
    static inline const QColor AmberBright    = QColor("#FFB733");
    static inline const QColor TextPrimary    = QColor("#F2F2F2");
    static inline const QColor TextMuted      = QColor("#8A93A2");
    static inline const QColor Green          = QColor("#00D26A");
    static inline const QColor Red            = QColor("#FF3B30");
    static inline const QColor Cyan           = QColor("#00BFFF");
    static inline const QColor GridLine       = QColor("#1A1F26");
};

QString buildBloombergStyleSheet();

} // namespace ft::ui
