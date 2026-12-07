// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Peter Altenbernd <peter.altenbernd@h-da.de>
// This file is part of PicSync.

#include "syncsession.h"
#include "appsettings.h"
#include "pathutils.h"
#include "platform/platform.h"
#include "statestore.h"
#include "synchistory.h"
#include "webdavclient.h"

#include <QDateTime>
#include <QLockFile>
#include <QMutexLocker>
#include <QSettings>

namespace PicSync {

namespace {
const int kStaleLockMs = 30 * 60 * 1000;
}

// Creates a session; nothing happens until run() is called.
SyncSession::SyncSession() = default;

// Destroys the session.
SyncSession::~SyncSession() = default;

// Returns the file that holds the sync state.
QString SyncSession::stateFilePath()
{
    return Platform::dataDirectory() + QStringLiteral("/syncstate.json");
}

// Returns the file that holds the sync history.
QString SyncSession::historyFilePath()
{
    return Platform::dataDirectory() + QStringLiteral("/history.json");
}

// Asks a running synchronisation to stop after the current file.
void SyncSession::requestStop(bool byUser)
{
    if (!byUser)
        m_stoppedBySystem = true;
    m_stopRequested = true;
    QMutexLocker locker(&m_mutex);
    if (m_engine)
        m_engine->requestStop();
}

// Runs a synchronisation started by the user and emits finished().
void SyncSession::runManual()
{
    Q_EMIT finished(run(true));
}

// Runs a background synchronisation and emits finished().
void SyncSession::runScheduled()
{
    Q_EMIT finished(run(false));
}

// Forwards engine progress to the notification and to listeners.
void SyncSession::onProgress(int done, int total, const QString &currentFile)
{
    if (total > 0 && done < total)
        Platform::showProgress(done, total, currentFile);
    Q_EMIT progress(done, total, currentFile);
}

// Runs the synchronisation in the calling thread and returns its result.
SyncResult SyncSession::run(bool manual)
{
    SyncResult result;
    result.manual = manual;
    result.startedAt = QDateTime::currentSecsSinceEpoch();

    // The app and the background service are separate processes: never run twice.
    QLockFile lock(Platform::dataDirectory() + QStringLiteral("/sync.lock"));
    lock.setStaleLockTime(kStaleLockMs);
    if (!lock.tryLock(0)) {
        result.errorMessage = tr("Another synchronisation is already running.");
        result.finishedAt = QDateTime::currentSecsSinceEpoch();
        return result;
    }

    QSettings qsettings;
    const AppSettings settings = AppSettings::load(qsettings, Platform::deviceName());
    SyncHistory history(historyFilePath());
    history.load();

    // Android sometimes starts the periodic job several times in a row (after
    // battery saving or a retry). Background runs that follow a successful
    // sync too closely are skipped silently (no history entry).
    const qint64 minGapSecs = qMax<qint64>(10 * 60, qint64(settings.intervalMinutes) * 60 / 2);
    if (!manual && history.succeededWithin(result.startedAt, minGapSecs)) {
        result.success = true;
        result.finishedAt = QDateTime::currentSecsSinceEpoch();
        return result;
    }

    QString password;
    const std::unique_ptr<CredentialStore> credentials = Platform::createCredentialStore();
    if (!settings.isComplete()) {
        result.errorMessage = tr("PicSync is not set up yet. Enter server, user and folder.");
    } else if (!credentials->load(settings.user, password)) {
        result.errorMessage = tr("No app password stored. Enter it in the settings.");
    } else if (!Platform::hasStorageAccess()) {
        result.errorMessage = tr("PicSync needs \"All files access\" to synchronise the gallery.");
    }
    if (!result.errorMessage.isEmpty()) {
        result.finishedAt = QDateTime::currentSecsSinceEpoch();
        history.append(result);
        Platform::showResult(result);
        return result;
    }

    const std::unique_ptr<LocalMediaStore> media = Platform::createMediaStore();
    WebDavClient remote(settings.serverUrl, settings.user, password, settings.remoteFolder);
    StateStore state(stateFilePath());
    if (!state.load())
        state.clear();   // corrupt state: start over (the first run never deletes anything)

    {
        QMutexLocker locker(&m_mutex);
        m_engine = std::make_unique<SyncEngine>(*media, remote, state);
        connect(m_engine.get(), &SyncEngine::progress, this, &SyncSession::onProgress);
        connect(m_engine.get(), &SyncEngine::phaseChanged, this, &SyncSession::phaseChanged);
    }

    const QString fingerprint = PathUtils::configFingerprint(settings.serverUrl, settings.user,
                                                            settings.remoteFolder);
    result = m_engine->run(manual, fingerprint);
    if (m_stoppedBySystem) {
        // Android ended the background task (e.g. its time limit for jobs).
        // What was transferred is kept; the next run continues.
        result.interrupted = true;
        result.success = false;
        result.errorMessage = tr("Interrupted by Android (time limit for background tasks). "
                                 "The sync continues automatically.");
    } else if (m_stopRequested) {
        result.errorMessage = tr("Stopped by user");
    }

    {
        QMutexLocker locker(&m_mutex);
        m_engine.reset();
    }

    if (result.quota.valid)
        saveQuota(result.quota);
    history.append(result);
    Platform::showResult(result);
    return result;
}

// Remembers the last known server space (shared by app and sync service).
void SyncSession::saveQuota(const QuotaInfo &quota)
{
    QSettings settings;
    settings.setValue(QStringLiteral("quota/used"), quota.usedBytes);
    settings.setValue(QStringLiteral("quota/available"), quota.availableBytes);
    settings.sync();
}

// Returns the last known server space ("valid" is false if never read).
QuotaInfo SyncSession::loadQuota()
{
    QSettings settings;
    settings.sync();   // the sync service may have written it
    QuotaInfo quota;
    if (settings.contains(QStringLiteral("quota/used"))) {
        quota.valid = true;
        quota.usedBytes = settings.value(QStringLiteral("quota/used")).toLongLong();
        quota.availableBytes = settings.value(QStringLiteral("quota/available"), -1).toLongLong();
    }
    return quota;
}

} // namespace PicSync
