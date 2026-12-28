// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Peter Altenbernd <peter.altenbernd@h-da.de>
// This file is part of PicSync.

#pragma once

#include <QIcon>
#include <QPixmap>
#include <QString>

class QAbstractScrollArea;
class QLabel;
class QWidget;

namespace PicSync {

/// Small formatting and resource helpers shared by the pages.
namespace Ui {

// Returns true if the phone (or desktop) currently uses a dark colour scheme.
bool systemPrefersDark();

// How the app chooses its colours (setting "Appearance").
enum class ThemeMode { Auto, Light, Dark };

// Returns the chosen appearance (stored in the app settings, default Auto).
ThemeMode themeMode();

// Stores the appearance and applies it at once.
void setThemeMode(ThemeMode mode);

// Returns true while the dark theme is applied.
bool isDarkTheme();

// Returns the application style sheet for the light or dark theme.
QString styleSheet(bool dark);

// Applies the light or dark theme (palette, style sheet, icon colours) that
// matches the phone's setting. Called at start and when the setting changes.
void applyTheme();

// Shows a bundled icon on a label and remembers it, so that refreshIcons()
// can recolour it when the theme changes.
void setIcon(QLabel &label, const QString &name, int logicalSize);

// Re-draws all icons set with setIcon() below "root" in the current theme.
void refreshIcons(QWidget &root);

// Returns one of the bundled icons (e.g. "sync", "settings_white") as pixmap of the given size.
QPixmap pixmap(const QString &name, int logicalSize);

// Returns one of the bundled icons as QIcon.
QIcon icon(const QString &name);

// Describes a sync interval, e.g. "every hour".
QString intervalText(int minutes);

// Formats a point in time relative to today, e.g. "today, 21:40".
QString timeText(qint64 secondsSinceEpoch);

// Formats a number of bytes, e.g. "7.6 GB".
QString sizeText(qint64 bytes);

// Enables finger scrolling without delaying taps and without stale paint.
void enableTouchScrolling(QAbstractScrollArea &area);

// Lets a text label shrink below the width of its longest word, so long file
// names or paths never widen the window beyond the screen.
void allowShrink(QLabel &label);

// Asks a yes/no question with translated buttons; returns true for "yes".
bool confirm(QWidget &parent, const QString &title, const QString &text);

// Shows an information message with a translated OK button.
void inform(QWidget &parent, const QString &title, const QString &text);

// Returns the "pretty" name of a gallery folder, e.g. "Camera" for "DCIM/Camera".
QString folderName(const QString &relativeFolder);

} // namespace Ui
} // namespace PicSync
