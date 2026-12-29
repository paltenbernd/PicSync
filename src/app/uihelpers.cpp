// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Peter Altenbernd <peter.altenbernd@h-da.de>
// This file is part of PicSync.

#include "uihelpers.h"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QFile>
#include <QPainter>
#include <QSettings>
#include <QPalette>
#include <QStyle>
#include <QStyleHints>
#include <QDateTime>
#include <QGuiApplication>
#include <QEventLoop>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QEvent>
#include <QFrame>
#include <QLabel>
#include <QScrollArea>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include <memory>
#include <QLocale>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QScroller>
#include <QScrollerProperties>
#include <QAbstractScrollArea>

namespace PicSync {
namespace Ui {

namespace {

/// Modal message shown inside the main window instead of in a window of its
/// own: separate Android windows of Qt Widgets could stay on screen without
/// reacting to taps (e.g. after the app had been in the background).
class OverlayDialog : public QWidget
{
public:
    // Creates the dimmed overlay covering the whole window of the parent.
    explicit OverlayDialog(QWidget &parent) : QWidget(parent.window())
    {
        setObjectName(QStringLiteral("dialogOverlay"));
        setAttribute(Qt::WA_StyledBackground);
        setFocusPolicy(Qt::StrongFocus);
        parentWidget()->installEventFilter(this);
        setGeometry(parentWidget()->rect());
    }

    // Shows the overlay and waits until a button (or back) was pressed.
    bool exec()
    {
        show();
        raise();
        setFocus();
        m_loop.exec();
        hide();
        return m_accepted;
    }

    // Ends the dialog with the given result.
    void finish(bool accepted)
    {
        m_accepted = accepted;
        m_loop.quit();
    }

    // Ends the dialog with "yes"/"OK".
    void accept() { finish(true); }

    // Ends the dialog with "no" (also the back key).
    void reject() { finish(false); }

protected:
    // Keeps the overlay as large as the window.
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == parentWidget() && event->type() == QEvent::Resize)
            setGeometry(parentWidget()->rect());
        return QWidget::eventFilter(watched, event);
    }

    // Closes the dialog with the Android back key.
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Back || event->key() == Qt::Key_Escape) {
            event->accept();
            reject();
            return;
        }
        QWidget::keyPressEvent(event);
    }

    // Taps beside the message do nothing (but never reach the page below).
    void mousePressEvent(QMouseEvent *event) override { event->accept(); }

private:
    QEventLoop m_loop;
    bool m_accepted = false;
};

} // namespace

namespace {

bool g_dark = false;   ///< The dark theme is applied.

/// Colours of one theme, filled into the @name@ placeholders of style.qss.
struct ThemeColours
{
    const char *name;
    const char *light;
    const char *dark;
};

const ThemeColours kColours[] = {
    { "text",           "#1F2933", "#E4E9EE" },
    { "window",         "#F2F5F8", "#121518" },
    { "header",         "#0082C9", "#005F94" },
    { "card",           "#FFFFFF", "#1D2227" },
    { "cardBorder",     "#E1E6EC", "#2C333A" },
    { "warnCard",       "#FFF6E5", "#3A2E16" },
    { "warnBorder",     "#F2C46D", "#7A5C20" },
    { "detail",         "#5B6B7C", "#9DABB8" },
    { "warnText",       "#B26A00", "#F2B451" },
    { "error",          "#C62828", "#F07070" },
    { "phase",          "#3C4A5C", "#B8C3CE" },
    { "link",           "#0082C9", "#5DB8EC" },
    { "pressed",        "#E6F3FA", "#22384A" },
    { "success",        "#2E9E5B", "#5CCB8C" },
    { "disabledBorder", "#DDE3E9", "#2C333A" },
    { "input",          "#FFFFFF", "#171B1F" },
    { "inputBorder",    "#C8D1DB", "#3A434C" },
    { "track",          "#DDE6EE", "#2E363E" },
    { "divider",        "#EEF1F4", "#2A3036" },
    { "scrollbar",      "#B8C4D0", "#4A5662" },
    { "overlay",        "rgba(0, 0, 0, 110)", "rgba(0, 0, 0, 170)" },
};

/// Single-colour (grey) icons that are recoloured for the dark theme.
bool isMonochromeIcon(const QString &name)
{
    return !name.endsWith(QLatin1String("_white")) && !name.endsWith(QLatin1String("_blue"))
           && name != QLatin1String("ok") && name != QLatin1String("warn")
           && name != QLatin1String("error");
}

/// Returns the colour of one theme entry.
QColor themeColour(const char *name, bool dark)
{
    for (const ThemeColours &c : kColours) {
        if (qstrcmp(c.name, name) == 0)
            return QColor(QString::fromLatin1(dark ? c.dark : c.light));
    }
    return QColor();
}

} // namespace

// Returns true if the phone (or desktop) currently uses a dark colour scheme.
bool systemPrefersDark()
{
    if (qEnvironmentVariableIsSet("PICSYNC_THEME"))   // "dark"/"light", for tests
        return qEnvironmentVariable("PICSYNC_THEME") == QLatin1String("dark");
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
#else
    return false;
#endif
}

// Returns the chosen appearance (stored in the app settings, default Auto).
ThemeMode themeMode()
{
    const QString value = QSettings().value(QStringLiteral("ui/theme")).toString();
    if (value == QLatin1String("light"))
        return ThemeMode::Light;
    if (value == QLatin1String("dark"))
        return ThemeMode::Dark;
    return ThemeMode::Auto;
}

// Stores the appearance and applies it at once.
void setThemeMode(ThemeMode mode)
{
    QSettings().setValue(QStringLiteral("ui/theme"),
                         mode == ThemeMode::Light ? QStringLiteral("light")
                         : mode == ThemeMode::Dark ? QStringLiteral("dark")
                                                   : QStringLiteral("auto"));
    applyTheme();
}

// Returns true while the dark theme is applied.
bool isDarkTheme()
{
    return g_dark;
}

// Returns the application style sheet for the light or dark theme.
QString styleSheet(bool dark)
{
    QFile file(QStringLiteral(":/style.qss"));
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    QString sheet = QString::fromUtf8(file.readAll());
    for (const ThemeColours &c : kColours) {
        sheet.replace(QLatin1Char('@') + QLatin1String(c.name) + QLatin1Char('@'),
                      QLatin1String(dark ? c.dark : c.light));
    }
    return sheet;
}

// Applies the light or dark theme: the one chosen under "Appearance", or
// with "Auto" the one that matches the phone's setting.
void applyTheme()
{
    auto *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    if (!app)
        return;
    const ThemeMode mode = themeMode();
    const bool dark = mode == ThemeMode::Dark || (mode == ThemeMode::Auto && systemPrefersDark());
    if (dark == g_dark && !app->styleSheet().isEmpty())
        return;
    g_dark = dark;
    // Palette for the parts the style sheet does not paint (check boxes, radio buttons).
    QPalette palette = app->style()->standardPalette();
    if (dark) {
        palette.setColor(QPalette::Window, themeColour("window", true));
        palette.setColor(QPalette::WindowText, themeColour("text", true));
        palette.setColor(QPalette::Base, themeColour("input", true));
        palette.setColor(QPalette::AlternateBase, themeColour("card", true));
        palette.setColor(QPalette::Text, themeColour("text", true));
        palette.setColor(QPalette::Button, themeColour("card", true));
        palette.setColor(QPalette::ButtonText, themeColour("text", true));
        palette.setColor(QPalette::Light, themeColour("inputBorder", true));
        palette.setColor(QPalette::Midlight, themeColour("inputBorder", true));
        palette.setColor(QPalette::Mid, themeColour("cardBorder", true));
        palette.setColor(QPalette::Dark, themeColour("window", true));
        palette.setColor(QPalette::Shadow, QColor(0, 0, 0));
        palette.setColor(QPalette::PlaceholderText, themeColour("detail", true));
        palette.setColor(QPalette::ToolTipBase, themeColour("card", true));
        palette.setColor(QPalette::ToolTipText, themeColour("text", true));
    }
    palette.setColor(QPalette::Highlight, QColor(0x00, 0x82, 0xC9));
    palette.setColor(QPalette::HighlightedText, QColor(Qt::white));
    app->setPalette(palette);
    app->setStyleSheet(styleSheet(dark));
    const QList<QWidget *> windows = QApplication::topLevelWidgets();
    for (QWidget *window : windows)
        refreshIcons(*window);
}

// Shows a bundled icon on a label and remembers it for refreshIcons().
void setIcon(QLabel &label, const QString &name, int logicalSize)
{
    label.setProperty("picsyncIcon", name);
    label.setProperty("picsyncIconSize", logicalSize);
    label.setPixmap(name.isEmpty() ? QPixmap() : pixmap(name, logicalSize));
}

// Re-draws all icons set with setIcon() below "root" in the current theme.
void refreshIcons(QWidget &root)
{
    const QList<QLabel *> labels = root.findChildren<QLabel *>();
    for (QLabel *label : labels) {
        const QString name = label->property("picsyncIcon").toString();
        if (!name.isEmpty())
            label->setPixmap(pixmap(name, label->property("picsyncIconSize").toInt()));
    }
}

// Returns one of the bundled icons (e.g. "sync", "settings_white") as pixmap of
// the given size; grey icons are drawn light in the dark theme.
QPixmap pixmap(const QString &name, int logicalSize)
{
    const qreal ratio = qGuiApp ? qGuiApp->devicePixelRatio() : 1.0;
    QPixmap source(QStringLiteral(":/icons/%1.png").arg(name));
    if (g_dark && isMonochromeIcon(name) && !source.isNull()) {
        QPainter painter(&source);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(source.rect(), themeColour("detail", true).lighter(115));
    }
    const int physical = qRound(logicalSize * ratio);
    QPixmap scaled = source.scaled(physical, physical, Qt::KeepAspectRatio,
                                   Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(ratio);
    return scaled;
}

// Returns one of the bundled icons as QIcon (recoloured like pixmap()).
QIcon icon(const QString &name)
{
    if (g_dark && isMonochromeIcon(name))
        return QIcon(pixmap(name, 64));
    return QIcon(QStringLiteral(":/icons/%1.png").arg(name));
}

// Describes a sync interval, e.g. "every hour".
QString intervalText(int minutes)
{
    // "About": Android decides the exact time of background runs.
    if (minutes < 60)
        return QCoreApplication::translate("Ui", "about every %n minute(s)", nullptr, minutes);
    if (minutes == 60)
        return QCoreApplication::translate("Ui", "about every hour");
    const int hours = minutes / 60;
    if (minutes < 1440)
        return QCoreApplication::translate("Ui", "about every %n hour(s)", nullptr, hours);
    return QCoreApplication::translate("Ui", "about once a day");
}

// Formats a point in time relative to today, e.g. "today, 21:40".
QString timeText(qint64 secondsSinceEpoch)
{
    if (secondsSinceEpoch <= 0)
        return QCoreApplication::translate("Ui", "never");
    const QDateTime when = QDateTime::fromSecsSinceEpoch(secondsSinceEpoch);
    const QLocale locale;
    const QString time = locale.toString(when.time(), QLocale::ShortFormat);
    const qint64 days = when.date().daysTo(QDate::currentDate());
    if (days == 0)
        return QCoreApplication::translate("Ui", "today, %1").arg(time);
    if (days == 1)
        return QCoreApplication::translate("Ui", "yesterday, %1").arg(time);
    return locale.toString(when, QLocale::ShortFormat);
}

// Formats a number of bytes, e.g. "7.6 GB".
QString sizeText(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat);
}

// Enables finger scrolling without delaying taps and without stale paint.
void enableTouchScrolling(QAbstractScrollArea &area)
{
    const QPointer<QWidget> viewport(area.viewport());   // owned by the scroll area
    QScroller::grabGesture(viewport.data(), QScroller::LeftMouseButtonGesture);
    const QPointer<QScroller> scroller(QScroller::scroller(viewport.data()));   // owned by Qt
    QScrollerProperties properties = scroller->scrollerProperties();
    // Deliver taps immediately, so text fields get the cursor where the finger is.
    properties.setScrollMetric(QScrollerProperties::MousePressEventDelay, 0.0);
    properties.setScrollMetric(QScrollerProperties::DragStartDistance, 0.004);
    const QVariant off = QVariant::fromValue(QScrollerProperties::OvershootAlwaysOff);
    properties.setScrollMetric(QScrollerProperties::VerticalOvershootPolicy, off);
    properties.setScrollMetric(QScrollerProperties::HorizontalOvershootPolicy, off);
    scroller->setScrollerProperties(properties);
    // Repaint the whole viewport on every scroll step; Android otherwise
    // occasionally keeps old pixels (e.g. checkboxes drawn over text fields).
    QObject::connect(area.verticalScrollBar(), &QScrollBar::valueChanged, viewport.data(),
                     qOverload<>(&QWidget::update));
}

// Lets a text label shrink below the width of its longest word, so long file
// names or paths never widen the window beyond the screen.
void allowShrink(QLabel &label)
{
    QSizePolicy policy = label.sizePolicy();
    policy.setHorizontalPolicy(QSizePolicy::Ignored);
    label.setSizePolicy(policy);
    label.setMinimumWidth(0);
}

namespace {

// Shows a dialog with title, (scrollable) text and one or two buttons; returns
// true if the primary button was pressed. Uses no QMessageBox, because extra
// windows of Qt Widgets need the full-flush workaround on Android.
bool runDialog(QWidget &parent, const QString &title, const QString &text,
               const QString &primaryText, const QString &secondaryText)
{
    OverlayDialog overlay(parent);
    // The white message card in the middle of the dimmed overlay.
    auto outer = std::make_unique<QVBoxLayout>();
    auto dialog = std::make_unique<QFrame>();
    dialog->setObjectName(QStringLiteral("infoDialog"));
    // Declared parents-first, so children are destroyed before their parents.
    auto layout = std::make_unique<QVBoxLayout>();
    auto heading = std::make_unique<QLabel>(title);
    auto scroll = std::make_unique<QScrollArea>();
    auto body = std::make_unique<QLabel>(text);
    auto buttons = std::make_unique<QHBoxLayout>();
    auto secondary = std::make_unique<QPushButton>(secondaryText);
    auto primary = std::make_unique<QPushButton>(primaryText);

    dialog->setLayout(layout.get());
    layout->setContentsMargins(18, 16, 18, 14);
    layout->setSpacing(10);
    heading->setObjectName(QStringLiteral("cardTitle"));
    heading->setWordWrap(true);
    allowShrink(*heading);
    body->setWordWrap(true);
    body->setTextInteractionFlags(Qt::TextSelectableByMouse);
    body->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    allowShrink(*body);
    scroll->setWidget(body.get());
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    enableTouchScrolling(*scroll);
    primary->setObjectName(QStringLiteral("primaryButton"));
    primary->setProperty("role", QStringLiteral("dialogPrimary"));
    secondary->setProperty("role", QStringLiteral("dialogSecondary"));
    QObject::connect(primary.get(), &QPushButton::clicked, &overlay, &OverlayDialog::accept);
    QObject::connect(secondary.get(), &QPushButton::clicked, &overlay, &OverlayDialog::reject);
    secondary->setVisible(!secondaryText.isEmpty());
    buttons->setSpacing(10);
    buttons->addWidget(secondary.get(), 1);
    buttons->addWidget(primary.get(), 1);
    layout->addWidget(heading.get());
    layout->addWidget(scroll.get(), 1);
    layout->addLayout(buttons.get());

    const QSize area = parent.window()->size();
    const int width = qMax(260, area.width() - 32);
    const int bodyHeight = body->heightForWidth(width - 40);
    const int height = qMin(area.height() * 4 / 5, bodyHeight + 150);
    dialog->setFixedSize(width, height);
    overlay.setLayout(outer.get());
    outer->addWidget(dialog.get(), 0, Qt::AlignCenter);
    return overlay.exec();
}

} // namespace

// Asks a yes/no question with translated buttons; returns true for "yes".
bool confirm(QWidget &parent, const QString &title, const QString &text)
{
    return runDialog(parent, title, text, QCoreApplication::translate("Ui", "Yes"),
                     QCoreApplication::translate("Ui", "No"));
}

// Shows an information message with a translated OK button. The dialog uses
// almost the full window width and scrolls long texts.
void inform(QWidget &parent, const QString &title, const QString &text)
{
    runDialog(parent, title, text, QCoreApplication::translate("Ui", "OK"), QString());
}

// Returns the "pretty" name of a gallery folder, e.g. "Camera" for "DCIM/Camera".
QString folderName(const QString &relativeFolder)
{
    if (relativeFolder.isEmpty())
        return QCoreApplication::translate("Ui", "(main folder)");
    return relativeFolder.section(QLatin1Char('/'), -1);
}

} // namespace Ui
} // namespace PicSync
