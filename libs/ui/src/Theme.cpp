#include "ft/ui/Theme.h"

namespace ft::ui {

QString buildBloombergStyleSheet() {
    return R"(
QMainWindow, QWidget {
    background-color: #000000;
    color: #F2F2F2;
    font-family: "Cascadia Mono", "Malgun Gothic", "Consolas", monospace;
    font-size: 12px;
}

QMainWindow::separator {
    background-color: #2A2E35;
    width: 3px;
    height: 3px;
}
QMainWindow::separator:hover {
    background-color: #FF9900;
}

QDockWidget {
    titlebar-close-icon: none;
    titlebar-normal-icon: none;
    color: #FF9900;
    font-weight: bold;
    border: 1px solid #2A2E35;
}
QDockWidget::title {
    background-color: #12151B;
    border-bottom: 1px solid #FF9900;
    padding: 4px 8px;
    text-align: left;
}

QTabBar::tab {
    background-color: #0F1218;
    color: #8A93A2;
    border: 1px solid #2A2E35;
    padding: 4px 10px;
}
QTabBar::tab:selected {
    background-color: #1A1F29;
    color: #FF9900;
    border-top: 2px solid #FF9900;
}

QLineEdit, QComboBox {
    background-color: #0B0E13;
    color: #FFB733;
    border: 1px solid #FF9900;
    padding: 4px 8px;
    selection-background-color: #FF9900;
    selection-color: #000000;
}

QPushButton {
    background-color: #141820;
    color: #FF9900;
    border: 1px solid #353B46;
    padding: 4px 10px;
    font-weight: bold;
}
QPushButton:hover {
    background-color: #FF9900;
    color: #000000;
}
QPushButton:pressed {
    background-color: #CC7A00;
    color: #000000;
}

QTableWidget, QListWidget, QPlainTextEdit {
    background-color: #06080B;
    alternate-background-color: #0B0E13;
    color: #F2F2F2;
    gridline-color: #1C212A;
    border: 1px solid #222730;
    selection-background-color: #2B210E;
    selection-color: #FFB733;
}

QHeaderView::section {
    background-color: #12161E;
    color: #FF9900;
    border: 1px solid #252B36;
    padding: 4px 6px;
    font-weight: bold;
}

QScrollBar:vertical, QScrollBar:horizontal {
    background: #06080B;
    width: 10px;
    height: 10px;
}
QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
    background: #2E3440;
    min-height: 20px;
}
QScrollBar::handle:hover {
    background: #FF9900;
}
)";
}

} // namespace ft::ui
