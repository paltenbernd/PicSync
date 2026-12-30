// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Peter Altenbernd <peter.altenbernd@h-da.de>
// This file is part of PicSync.

#pragma once

#include "appsettings.h"
#include "interfaces.h"
#include "syncmodel.h"

#include <QLocale>
#include <QString>

#include <memory>

namespace PicSync {

/// Everything that differs between Android and desktop builds.
///
/// The Android implementation (platform_android.cpp) talks to the Android
/// framework through JNI; the desktop implementation (platform_desktop.cpp)
/// provides simple stand-ins so the app can be developed and tested on a PC.
namespace Platform {

// Returns the user-visible name of the phone (Settings > About phone > Device name).
QString deviceName();

// Returns the private directory for state, history and lock files.
QString dataDirectory();

// Returns the language the phone (or Android's per-app language setting)
// asks for. On Android this is read from Java, so it is right in the
// background service process as well.
QLocale systemLocale();

// Returns the root of the phone's shared storage (where the gallery lives).
QString sharedStorageRoot();

// Creates the access object for the gallery media.
std::unique_ptr<LocalMediaStore> createMediaStore();

// Creates the protected storage for the Nextcloud app password.
std::unique_ptr<CredentialStore> createCredentialStore();

// Returns true if PicSync may read, write and delete all gallery files.
bool hasStorageAccess();

// Opens the system page on which the user grants "All files access".
void requestStorageAccess();

// Returns true if PicSync may show notifications.
bool hasNotificationPermission();

// Asks the user for permission to show notifications.
void requestNotificationPermission();

// Returns true if Android's battery optimisation is off for PicSync, so that
// background syncs run closer to the chosen interval.
bool isBatteryOptimizationOff();

// Asks the user to switch battery optimisation off for PicSync.
void requestBatteryOptimizationOff();

// Registers (or replaces) the periodic background synchronisation.
void scheduleSync(const AppSettings &settings);

// Removes the periodic background synchronisation.
void cancelScheduledSync();

// Shows or updates the progress notification of a running sync.
void showProgress(int done, int total, const QString &file);

// Shows the result of a finished sync (errors always, successes only if files changed).
void showResult(const SyncResult &result);

// Removes the progress notification.
void clearProgress();

// Tells the background job that the sync service has finished its work.
void signalServiceFinished();

// Asks the sync service to run a manual synchronisation in the background.
// Returns false if there is no such service (desktop): the app syncs itself.
bool requestManualSync();

// Asks the running synchronisation (in the app or in the service) to stop.
void requestStopSync();

// Turns the running sync service into a foreground service (manual runs),
// so Android does not freeze it while the user uses other apps.
void enterForeground();

// Ends the foreground state and stops the manually started sync service.
void leaveForeground();

// Returns true if this process was started as the background sync service.
bool isServiceProcess(int argc, char **argv);

} // namespace Platform
} // namespace PicSync
