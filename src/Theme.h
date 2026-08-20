#pragma once

#include <QString>

// Corporate design standard:
//   Dominant  (60%)  #003ba0  dark blue   - backgrounds
//   Secondary (30%)  #60b2e1  light blue  - buttons, frames, titles
//   Accent    (10%)  #e84c3c  red         - patient response button
//              plus  #ce713f  orange      - progress / highlights
// Font: Roboto Condensed (bold / medium / regular)
namespace Theme
{
inline QString styleSheet()
{
    return QStringLiteral(R"(
QMainWindow, QDialog, QMessageBox {
    background-color: #003ba0;
}
QWidget {
    color: #ffffff;
    font-family: "Roboto Condensed";
}
QLabel {
    background: transparent;
}
QGroupBox {
    border: 1px solid #60b2e1;
    border-radius: 6px;
    margin-top: 14px;
    font-weight: bold;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 8px;
    padding: 0 4px;
    color: #60b2e1;
}
QPushButton {
    background-color: #60b2e1;
    color: #00265f;
    border: none;
    border-radius: 5px;
    padding: 6px 14px;
    font-weight: 500;
}
QPushButton:hover {
    background-color: #7cc3ea;
}
QPushButton:pressed {
    background-color: #4d9fd0;
}
QPushButton:disabled {
    background-color: #2f5cb0;
    color: #7f97c9;
}
QPushButton#responseButton {
    background-color: #e84c3c;
    color: #ffffff;
    font-weight: bold;
}
QPushButton#responseButton:hover {
    background-color: #f0604f;
}
QPushButton#responseButton:pressed {
    background-color: #c93e30;
}
QPushButton#responseButton:disabled {
    background-color: #8c4a44;
    color: #c9a5a1;
}
QComboBox, QSpinBox, QDoubleSpinBox, QLineEdit, QDateEdit, QTextEdit, QPlainTextEdit {
    background-color: #ffffff;
    color: #1a1a1a;
    border: 1px solid #60b2e1;
    border-radius: 4px;
    padding: 3px 6px;
    selection-background-color: #60b2e1;
    selection-color: #00265f;
}
QComboBox QAbstractItemView {
    background-color: #ffffff;
    color: #1a1a1a;
    selection-background-color: #60b2e1;
    selection-color: #00265f;
}
QProgressBar {
    border: 1px solid #60b2e1;
    border-radius: 4px;
    background-color: #00265f;
    color: #ffffff;
    text-align: center;
}
QProgressBar::chunk {
    background-color: #ce713f;
    border-radius: 3px;
}
QCheckBox::indicator {
    width: 15px;
    height: 15px;
    border: 1px solid #60b2e1;
    border-radius: 3px;
    background-color: #ffffff;
}
QCheckBox::indicator:checked {
    background-color: #60b2e1;
}
QMenuBar {
    background-color: #00265f;
    color: #ffffff;
}
QMenuBar::item:selected {
    background-color: #60b2e1;
    color: #00265f;
}
QMenu {
    background-color: #003ba0;
    color: #ffffff;
    border: 1px solid #60b2e1;
}
QMenu::item:selected {
    background-color: #60b2e1;
    color: #00265f;
}
QScrollBar:vertical {
    background: #00265f;
    width: 12px;
}
QScrollBar::handle:vertical {
    background: #60b2e1;
    border-radius: 5px;
    min-height: 24px;
}
)");
}
} // namespace Theme
