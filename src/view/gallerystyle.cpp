#include "gallerystyle.h"

#include <QLabel>
#include <QPainter>
#include <QPushButton>

/*!
    \class GalleryStyle
    \brief Provides common controls and colors for Technique Gallery.

    Paper text is always displayed as plain text.
*/

QString GalleryStyle::sheet()
{
    return QStringLiteral(R"(
    QWidget { color: #172c40; font-size: 14px; }
    QMainWindow, QDialog, QWidget#body { background: #f3f6f8; }
    QFrame#bar { background: #ffffff; border-bottom: 1px solid #dbe3ea; }
    QFrame#reviewBar { background: #e3f5f0; border-bottom: 1px solid #a8d8cb; }
    QFrame#tagSidebar { background: white; border: 1px solid #dbe3ea; border-radius: 10px; }
    QWidget#tagGroups { background: white; }
    QScrollBar:vertical { width: 10px; background: transparent; margin: 0; }
    QScrollBar:horizontal { height: 9px; background: transparent; margin: 0; }
    QScrollBar::handle { background: #beced8; border-radius: 4px; min-height: 28px; min-width: 28px; }
    QScrollBar::handle:hover { background: #7794a7; }
    QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
    QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
    QFrame#tagSidebar QProgressBar { border: 0; border-radius: 1px; background: #e9eff3; }
    QFrame#tagSidebar QProgressBar::chunk { background: #32998d; border-radius: 1px; }
    QTableWidget#tagMatrix { background: white; gridline-color: #e1ebef; selection-background-color: #086e68; }
    QTableWidget#authors { background: white; border: 1px solid #d3dfe6; border-radius: 7px; }
    QTableWidget#authors::item { padding: 0 6px; }
    QTableWidget#authors::item:selected, QListWidget#authorPapers::item:selected {
        background: #def2ef; color: #055e59; }
    QListWidget#authorPapers::item { padding: 10px 6px; border-bottom: 1px solid #e2eaf0; }
    QTableWidget#authors QHeaderView::section,
    QTableWidget#tagMatrix QHeaderView::section { background: #edf3f6; font-weight: 550; padding: 9px;
                                               border: 1px solid white; font-size: 13px; }
    QComboBox { combobox-popup: 0; background-color: white; color: #172c40; }
    QComboBox QAbstractItemView {
        background-color: white; alternate-background-color: white; color: #172c40;
        selection-background-color: #d7f1ec; selection-color: #103f3b; border: 1px solid #cddbe3; }
    QComboBox QAbstractItemView::item { background-color: white; color: #172c40; padding: 4px 8px; }
    QComboBox QAbstractItemView::item:selected, QComboBox QAbstractItemView::item:hover {
        background-color: #d7f1ec; color: #103f3b; }
    QComboBox#countBy, QComboBox#rowCategory, QComboBox#columnCategory {
        background: white; border: 1px solid #cddbe3; padding: 6px 20px 6px 8px; border-radius: 6px; }
    QScrollArea#activeFilters, QScrollArea#activeFilters > QWidget { background: transparent; }
    QPushButton#chip, QPushButton#negativeChip { padding: 4px 10px; font-size: 13px; }
    QFrame#panel { background: #ffffff; border: 1px solid #dbe3ea; border-radius: 14px; }
    QLabel { background: transparent; border: none; }
    QLabel#brand { font-weight: 700; font-size: 19px; }
    QLabel#heading { font-size: 25px; font-weight: 700; }
    QLabel#title { font-size: 18px; font-weight: 650; }
    QLabel#summary { font-size: 15px; }
    QLabel#muted { font-size: 13px; color: #536c80; }
    QLabel#section { font-size: 12px; font-weight: 700; color: #08756e; letter-spacing: 1px; }
    QLabel#count { font-size: 13px; color: #365268; background: #e2eaf0;
                   border-radius: 10px; padding: 2px 8px; font-weight: 600; }
    QPushButton { border: 1px solid #d1dce4; background: #ffffff; border-radius: 7px;
                  padding: 7px 12px; font-weight: 550; min-height: 18px; }
    QPushButton:hover { background: #eaf3f4; border-color: #9fbbc0; }
    QPushButton:pressed { background: #d5e8e7; }
    QPushButton:focus, QLineEdit:focus, QPlainTextEdit:focus, QListWidget:focus { border-color: #078980; }
    QPushButton:disabled { color: #8999a7; background: #f5f7f8; border-color: #e6edf1; }
    QPushButton#primary { color: white; background: #06756e; border-color: #06756e; padding: 8px 15px; }
    QPushButton#primary:disabled { background: #809d9c; }
    QPushButton#primary::menu-indicator { width: 0; height: 0; }
    QPushButton#primary:hover { background: #075e5a; }
    QPushButton#primary:focus { border-color: #0f433f; }
    QPushButton#quiet { color: #086e68; background: transparent; border-color: transparent; padding: 4px 6px; }
    QPushButton#quiet:hover { background: #e8f5f2; }
    QPushButton#mode:checked, QPushButton#chip { background: #e1f3ee; color: #05665e; border-color: #a5cec7; }
    QPushButton#category { background: #f0f5f7; color: #243e52; text-align: left; border: none;
                           font-size: 13px; font-weight: 650; padding: 5px; }
    QPushButton#category:hover { background: #deecef; }
    QPushButton[tagAction] { text-align: left; background: white; border: none; padding: 3px;
                             font-size: 13px; font-weight: 450; }
    QPushButton#exclude { color: #557186; border: 0; padding: 2px; }
    QPushButton[tagAction]:hover, QPushButton#exclude:hover { background: #e8f5f2; }
    QPushButton[tagAction="positive"] { background: #e1f3ee; color: #05665e; font-weight: 650; }
    QPushButton[tagAction="negative"], QPushButton#exclude:checked, QPushButton#negativeChip {
        background: #ffede8; color: #9a4328; border-color: #e9bdaa; }
    QPushButton#cover:disabled { color: #06685f; border-color: #c5e6de; background: #e2f5ed; }
    QPushButton#small { padding: 4px 9px; font-size: 15px; }
    QPushButton#thumb { padding: 3px; border: 2px solid #e2e8ed; border-radius: 7px; }
    QPushButton#thumb:checked { border-color: #04877d; background: #ddf3ee; }
    QPushButton#location { padding: 8px 12px; }
    QPushButton#location::menu-indicator { width: 0px; height: 0px; }
    QMenu { background-color: white; color: #172c40; border: 1px solid #dbe3ea; padding: 4px; }
    QMenu::item { color: #172c40; background-color: white; padding: 6px 18px; }
    QMenu::item:selected { color: #103f3b; background-color: #d7f1ec; }
    QMenu::item:disabled { color: #708290; }
    QMenuBar { background: white; }
    QMenuBar::item:selected { background: #e2f5ed; }
    QLineEdit, QPlainTextEdit, QListWidget { background: #fff; color: #172c40;
        border: 1px solid #d3dfe6; border-radius: 7px; padding: 7px;
        selection-background-color: #c2e9e4; selection-color: #172c40; }
    QLineEdit#search { background: #f3f6f8; border-color: #e2e9ed; padding: 9px; }
    QLineEdit#search:focus { border-color: #078980; background: white; }
    QListWidget#cards { background: transparent; border: 0; padding: 0; outline: 0; }
    QListWidget::item { padding: 5px; }
    QListWidget#cards::item { padding: 0; }
    QListWidget#categories::item:selected { color: #056961; background: #def2ef; border-radius: 5px; }
    QScrollArea, QGraphicsView { border: none; background: white; }
    QTabWidget::pane { border: 1px solid #dbe3ea; background: white; border-radius: 7px; }
    QTabBar::tab { background: transparent; padding: 8px 20px; color: #516b7e; }
    QTabBar::tab:selected { color: #056961; border-bottom: 2px solid #08756e; }
    QSlider::groove:horizontal { height: 4px; border-radius: 2px; background: #c8d5de; }
    QSlider::sub-page:horizontal { background: #0a8279; border-radius: 2px; }
    QSlider::handle:horizontal { background: #fff; border: 2px solid #08756e;
                                width: 12px; margin: -6px 0; border-radius: 8px; }
    )");
}

QLabel *GalleryStyle::label(const QString &text, const QString &style)
{
    auto *result = new QLabel;
    result->setTextFormat(Qt::PlainText);
    result->setText(text);
    result->setObjectName(style);
    result->setWordWrap(true);
    result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return result;
}

QPushButton *GalleryStyle::button(const QString &text, const QString &style)
{
    auto *result = new QPushButton(text);
    result->setObjectName(style);
    result->setCursor(Qt::PointingHandCursor);
    result->setAutoDefault(false);
    return result;
}

QIcon GalleryStyle::icon(const QString &name)
{
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(2, 2);
    p.setPen(QPen(QColor("#476579"), 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (name == "search") {
        p.drawEllipse(QPointF(13, 13), 9, 9);
        p.drawLine(20, 20, 28, 28);
    } else if (name == "folder") {
        p.drawPolygon(QPolygonF{{2, 6}, {12, 6}, {16, 10}, {30, 10}, {30, 26}, {2, 26}});
        p.drawLine(3, 14, 29, 14);
    } else {
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 9; ++i) {
            if (i == 2 || i == 3 || i == 7)
                continue;
            p.setBrush(QColor(i == 1 || i == 5 ? "#40b5a6" : "#066d67"));
            p.drawRoundedRect(QRectF(i % 3 * 11, i / 3 * 11, 9, 9), 2, 2);
        }
    }
    return QIcon(image);
}
