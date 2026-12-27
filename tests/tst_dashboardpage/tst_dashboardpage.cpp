// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Peter Altenbernd <peter.altenbernd@h-da.de>
// This file is part of PicSync.

#include "dashboardpage.h"
#include "historypage.h"
#include "syncmodel.h"
#include "statestore.h"
#include "synchistory.h"
#include "platform/platform.h"
#include "syncsession.h"
#include "uihelpers.h"

#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QTreeWidget>
#include <QRadioButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <memory>

using namespace PicSync;

namespace {
const int kPhoneWidth = 400;   // logical width of a phone screen
}

/// Widget tests of the dashboard (run offscreen on the build machine).
class TestDashboardPage : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    // Starts every test with empty state and history.
    void init();

    // A long file name during the sync must not make the page wider than the phone.
    void longFileNameKeepsWidth();
    // Long texts in the cards (paths, errors) must not widen the page either.
    void longTextsKeepWidth();
    // Every folder is listed with number of files and size; no "+ n more".
    void listsAllFoldersWithSizes();
    // Two folders with the same last name are shown with their full path.
    void duplicateFolderNamesAreDisambiguated();
    // The warning sign comes with a status line and a tap explanation listing the files.
    void waitingDeletionsAreExplained();
    // A failed sync shows the error in the explanation.
    void failedSyncIsExplained();
    // Folders are sorted by storage space, not by number of files.
    void foldersSortedBySize();
    // Dated sub-folders are combined into one album entry.
    void datedFoldersAreGrouped();
    // The storage card shows the space on the phone.
    void phoneSpaceIsShown();
    // Server space stays visible when the history has none (e.g. after clearing it).
    void rememberedQuotaIsShown();
    // The history shows only relevant runs by default; "All" shows every run.
    void historyFilter();
    // A run that Android interrupted is a warning with counts, not an error.
    void interruptedRunIsNoError();
    // The dark theme fills every colour and draws dark cards with light icons.
    void darkTheme();
    // Messages appear inside the main window (no separate window) and react to taps.
    void dialogIsOverlayInWindow();
    // The back key closes a message like "No".
    void dialogClosesWithBackKey();

public Q_SLOTS:
    // Taps the "yes"/"OK" button of the open message (called by a timer).
    void tapPrimary();
    // Presses the back key in the open message (called by a timer).
    void pressBack();

private:
    // Writes a sync state with the given number of files per folder.
    static void writeState(const QList<std::pair<QString, int>> &folders,
                           qint64 fileSize = 1000000);
    // Returns the open message overlay, if there is one.
    static QWidget *openOverlay();
    // Returns the texts of all labels on the page.
    static QStringList labelTexts(const QWidget &page);
};

// Starts every test with empty state and history.
void TestDashboardPage::init()
{
    QFile::remove(SyncSession::stateFilePath());
    QFile::remove(SyncSession::historyFilePath());
    QSettings settings;
    settings.clear();
}

// Writes a sync state with the given number of files per folder.
void TestDashboardPage::writeState(const QList<std::pair<QString, int>> &folders,
                                   qint64 fileSize)
{
    StateStore state(SyncSession::stateFilePath());
    for (const std::pair<QString, int> &folder : folders) {
        for (int i = 0; i < folder.second; ++i) {
            StateEntry e;
            e.relativePath = folder.first + QStringLiteral("/IMG_%1.jpg").arg(i);
            e.localSize = fileSize;
            state.setEntry(e);
        }
    }
    QVERIFY(state.save());
}

// Returns the texts of all labels on the page.
QStringList TestDashboardPage::labelTexts(const QWidget &page)
{
    QStringList texts;
    const QList<QLabel *> labels = page.findChildren<QLabel *>();
    for (int i = 0; i < labels.size(); ++i) {
        const QPointer<QLabel> label(labels.at(i));
        if (label->isVisibleTo(&page))
            texts << label->text();
    }
    return texts;
}

// A long file name during the sync must not make the page wider than the phone.
void TestDashboardPage::longFileNameKeepsWidth()
{
    DashboardPage page;
    page.resize(kPhoneWidth, 800);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    page.setRunning(true);
    page.setProgress(0, 83, QStringLiteral("DCIM/Camera/") + QString(160, QLatin1Char('x'))
                     + QStringLiteral(".jpg"));
    QVERIFY2(page.minimumSizeHint().width() <= kPhoneWidth,
             qPrintable(QString::number(page.minimumSizeHint().width())));
    QVERIFY(page.sizeHint().width() <= kPhoneWidth + 100);
}

// Long texts in the cards (paths, errors) must not widen the page either.
void TestDashboardPage::longTextsKeepWidth()
{
    QSettings settings;
    settings.setValue(QStringLiteral("server/url"), QStringLiteral("https://magentacloud.de"));
    settings.setValue(QStringLiteral("server/user"), QStringLiteral("120049010000000000179901"));
    settings.setValue(QStringLiteral("server/folder"),
                      QStringLiteral("PicSync/") + QString(80, QLatin1Char('F')));
    SyncHistory history(SyncSession::historyFilePath());
    SyncResult failed;
    failed.finishedAt = 1;
    failed.errorMessage = QStringLiteral("Cannot read /storage/emulated/0/")
            + QString(150, QLatin1Char('y'));
    QVERIFY(history.append(failed));
    writeState({ { QStringLiteral("Pictures/") + QString(90, QLatin1Char('z')), 3 } });

    DashboardPage page;
    page.refresh();
    QVERIFY2(page.minimumSizeHint().width() <= kPhoneWidth,
             qPrintable(QString::number(page.minimumSizeHint().width())));
}

// Every folder is listed with number of files and size; no "+ n more".
void TestDashboardPage::listsAllFoldersWithSizes()
{
    QList<std::pair<QString, int>> folders;
    for (int i = 1; i <= 12; ++i)
        folders.append({ QStringLiteral("Pictures/Folder%1").arg(i, 2, 10, QLatin1Char('0')), i });
    writeState(folders);

    DashboardPage page;
    page.refresh();
    const QStringList texts = labelTexts(page);
    for (int i = 1; i <= 12; ++i)
        QVERIFY2(texts.contains(QStringLiteral("Folder%1").arg(i, 2, 10, QLatin1Char('0'))),
                 qPrintable(QString::number(i)));
    // Untranslated plural forms read "file(s)" in this test.
    QVERIFY2(texts.contains(QStringLiteral("12 file(s) · 12.0 MB")),
             qPrintable(texts.join(QLatin1Char('|'))));
    QVERIFY(texts.contains(QStringLiteral("1 file(s) · 1.0 MB")));
    for (const QString &text : texts)
        QVERIFY2(!text.contains(QLatin1String("more")), qPrintable(text));
}

// Folders are sorted by storage space, not by number of files.
void TestDashboardPage::foldersSortedBySize()
{
    writeState({ { QStringLiteral("Pictures/ManySmall"), 20 } }, 1000);
    StateStore state(SyncSession::stateFilePath());
    QVERIFY(state.load());
    for (int i = 0; i < 2; ++i) {
        StateEntry e;
        e.relativePath = QStringLiteral("Movies/FewBig/VID_%1.mp4").arg(i);
        e.localSize = 50000000;
        state.setEntry(e);
    }
    QVERIFY(state.save());

    DashboardPage page;
    page.refresh();
    const QStringList texts = labelTexts(page);
    const int big = texts.indexOf(QStringLiteral("FewBig"));
    const int small = texts.indexOf(QStringLiteral("ManySmall"));
    QVERIFY(big >= 0 && small >= 0);
    QVERIFY2(big < small, qPrintable(texts.join(QLatin1Char('|'))));
}

// Dated sub-folders are combined into one album entry.
void TestDashboardPage::datedFoldersAreGrouped()
{
    writeState({ { QStringLiteral("apple/2026/09"), 2 }, { QStringLiteral("apple/2025/07"), 3 },
                 { QStringLiteral("DCIM/Camera"), 1 } });
    DashboardPage page;
    page.refresh();
    const QStringList texts = labelTexts(page);
    QVERIFY2(texts.contains(QStringLiteral("apple")), qPrintable(texts.join(QLatin1Char('|'))));
    QVERIFY(!texts.contains(QStringLiteral("apple/2026/09")));
    QVERIFY(texts.contains(QStringLiteral("5 file(s) · 5.0 MB")));
    QVERIFY(texts.contains(QStringLiteral("2")));   // two albums
}

// The storage card shows the space on the phone.
void TestDashboardPage::phoneSpaceIsShown()
{
    writeState({ { QStringLiteral("DCIM/Camera"), 1 } });
    DashboardPage page;
    page.refresh();
    const QStringList texts = labelTexts(page);
    QVERIFY(texts.contains(Platform::deviceName()));
    bool free = false;
    for (const QString &text : texts)
        free = free || text.endsWith(QStringLiteral(" free"));
    QVERIFY2(free, qPrintable(texts.join(QLatin1Char('|'))));
}

// Server space stays visible when the history has none (e.g. after clearing it).
void TestDashboardPage::rememberedQuotaIsShown()
{
    writeState({ { QStringLiteral("DCIM/Camera"), 1 } });
    SyncHistory history(SyncSession::historyFilePath());
    QVERIFY(history.clear());
    QuotaInfo quota;
    quota.valid = true;
    quota.usedBytes = 2000000000;
    quota.availableBytes = 8000000000;
    SyncSession::saveQuota(quota);

    DashboardPage page;
    page.refresh();
    const QStringList texts = labelTexts(page);
    QVERIFY2(texts.contains(QStringLiteral("2.0 GB of 10.0 GB used · 8.0 GB free")),
             qPrintable(texts.join(QLatin1Char('|'))));
    QSettings().remove(QStringLiteral("quota"));
}

// The history shows only relevant runs by default; "All" shows every run.
void TestDashboardPage::historyFilter()
{
    QSettings().remove(QStringLiteral("history"));
    SyncHistory history(SyncSession::historyFilePath());
    QVERIFY(history.clear());
    SyncResult nothing;
    nothing.success = true;
    SyncResult uploaded;
    uploaded.success = true;
    uploaded.uploaded = 2;
    SyncResult failed;
    failed.errorMessage = QStringLiteral("offline");
    QVERIFY(history.append(nothing));
    QVERIFY(history.append(uploaded));
    QVERIFY(history.append(nothing));
    QVERIFY(history.append(failed));

    HistoryPage page;
    const QPointer<QTreeWidget> tree(page.findChild<QTreeWidget *>(QStringLiteral("history")));
    const QPointer<QRadioButton> all(page.findChild<QRadioButton *>(QStringLiteral("allRuns")));
    const QPointer<QRadioButton> relevant(
        page.findChild<QRadioButton *>(QStringLiteral("relevantOnly")));
    QVERIFY(tree && all && relevant);
    QVERIFY(relevant->isChecked());
    QCOMPARE(tree->topLevelItemCount(), 2);
    all->click();
    QCOMPARE(tree->topLevelItemCount(), 4);
    QVERIFY(!QSettings().value(QStringLiteral("history/relevantOnly")).toBool());

    // The choice is remembered.
    HistoryPage again;
    QCOMPARE(again.findChild<QTreeWidget *>(QStringLiteral("history"))->topLevelItemCount(), 4);
    QSettings().remove(QStringLiteral("history"));

    // Only uneventful runs: a hint instead of an empty list.
    QVERIFY(history.clear());
    QVERIFY(history.append(nothing));
    HistoryPage quiet;
    QCOMPARE(quiet.findChild<QTreeWidget *>(QStringLiteral("history"))->topLevelItemCount(), 0);
    bool hint = false;
    const QList<QLabel *> labels = quiet.findChildren<QLabel *>();
    for (QLabel *label : labels)
        hint = hint || label->text().contains(QStringLiteral("\"All\""));
    QVERIFY(hint);
}

// A run that Android interrupted is a warning with counts, not an error.
void TestDashboardPage::interruptedRunIsNoError()
{
    writeState({ { QStringLiteral("DCIM/Camera"), 1 } });
    SyncHistory history(SyncSession::historyFilePath());
    QVERIFY(history.clear());
    SyncResult r;
    r.interrupted = true;
    r.downloaded = 66;
    r.errorMessage = QStringLiteral("Interrupted by Android");
    QVERIFY(history.append(r));

    DashboardPage page;
    page.refresh();
    const QStringList texts = labelTexts(page);
    QVERIFY2(texts.contains(QStringLiteral("Sync is continuing in steps. Tap for details.")),
             qPrintable(texts.join(QLatin1Char('|'))));
    bool counts = false;
    for (const QString &text : texts)
        counts = counts || text.contains(QStringLiteral("66 down"));
    QVERIFY(counts);

    HistoryPage historyPage;
    const QPointer<QTreeWidget> tree(historyPage.findChild<QTreeWidget *>(QStringLiteral("history")));
    QVERIFY(tree);
    QCOMPARE(tree->topLevelItemCount(), 1);
    QVERIFY(tree->topLevelItem(0)->text(0).contains(QStringLiteral("↓ 66")));
    QVERIFY(tree->topLevelItem(0)->text(0).contains(QStringLiteral("Interrupted by Android")));
}

// The dark theme fills every colour and draws dark cards with light icons.
void TestDashboardPage::darkTheme()
{
    const QString light = Ui::styleSheet(false);
    const QString dark = Ui::styleSheet(true);
    const QString lightRules = light.mid(light.indexOf(QStringLiteral("*/")));
    const QString darkRules = dark.mid(dark.indexOf(QStringLiteral("*/")));
    QVERIFY(!lightRules.contains(QLatin1Char('@')));
    QVERIFY(!darkRules.contains(QLatin1Char('@')));
    QVERIFY(light != dark);

    writeState({ { QStringLiteral("DCIM/Camera"), 1 } });
    qputenv("PICSYNC_THEME", "dark");
    Ui::applyTheme();
    QVERIFY(Ui::isDarkTheme());
    {
        DashboardPage page;
        page.resize(kPhoneWidth, 900);
        page.refresh();
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const QImage shot = page.grab().toImage();
        const QColor background = shot.pixelColor(4, shot.height() - 4);
        QVERIFY2(background.lightness() < 60, qPrintable(background.name()));

        // A card's grey icon is drawn light, a card itself is dark.
        const QList<QLabel *> labels = page.findChildren<QLabel *>();
        bool checked = false;
        for (QLabel *label : labels) {
            if (label->property("picsyncIcon").toString() != QLatin1String("server"))
                continue;
            const QImage icon = label->pixmap().toImage();
            int maxLightness = 0;
            for (int y = 0; y < icon.height(); ++y)
                for (int x = 0; x < icon.width(); ++x)
                    if (icon.pixelColor(x, y).alpha() > 200)
                        maxLightness = qMax(maxLightness, icon.pixelColor(x, y).lightness());
            QVERIFY2(maxLightness > 150, qPrintable(QString::number(maxLightness)));
            const QColor card = shot.pixelColor(label->mapTo(&page, QPoint(0, 0)).x() - 6,
                                                label->mapTo(&page, QPoint(0, 0)).y());
            QVERIFY2(card.lightness() < 60, qPrintable(card.name()));
            checked = true;
        }
        QVERIFY(checked);
    }
    qputenv("PICSYNC_THEME", "light");
    Ui::applyTheme();
    QVERIFY(!Ui::isDarkTheme());
}

// Returns the open message overlay, if there is one.
QWidget *TestDashboardPage::openOverlay()
{
    const QList<QWidget *> windows = QApplication::topLevelWidgets();
    for (int i = 0; i < windows.size(); ++i) {
        const QPointer<QWidget> window(windows.at(i));
        const QPointer<QWidget> overlay(
            window->findChild<QWidget *>(QStringLiteral("dialogOverlay")));
        if (overlay && overlay->isVisible())
            return overlay.data();
    }
    return nullptr;
}

// Taps the "yes"/"OK" button of the open message (called by a timer).
void TestDashboardPage::tapPrimary()
{
    const QPointer<QWidget> overlay(openOverlay());
    QVERIFY(overlay);
    QVERIFY(!overlay->isWindow());
    const QPointer<QPushButton> button(
        overlay->findChild<QPushButton *>(QStringLiteral("primaryButton")));
    QVERIFY(button);
    QTest::mouseClick(button.data(), Qt::LeftButton);
}

// Presses the back key in the open message (called by a timer).
void TestDashboardPage::pressBack()
{
    const QPointer<QWidget> overlay(openOverlay());
    QVERIFY(overlay);
    QTest::keyClick(overlay.data(), Qt::Key_Back);
}

// Messages appear inside the main window (no separate window) and react to taps.
void TestDashboardPage::dialogIsOverlayInWindow()
{
    DashboardPage page;
    page.resize(kPhoneWidth, 800);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    const int windows = QApplication::topLevelWidgets().size();
    QTimer::singleShot(200, this, &TestDashboardPage::tapPrimary);
    QVERIFY(Ui::confirm(page, QStringLiteral("Title"), QStringLiteral("Question?")));
    QCOMPARE(QApplication::topLevelWidgets().size(), windows);
    QVERIFY(!openOverlay());
}

// The back key closes a message like "No".
void TestDashboardPage::dialogClosesWithBackKey()
{
    DashboardPage page;
    page.resize(kPhoneWidth, 800);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    QTimer::singleShot(200, this, &TestDashboardPage::pressBack);
    QVERIFY(!Ui::confirm(page, QStringLiteral("Title"), QStringLiteral("Question?")));
}

// Two folders with the same last name are shown with their full path.
void TestDashboardPage::duplicateFolderNamesAreDisambiguated()
{
    writeState({ { QStringLiteral("Pictures/Signal"), 2 },
                 { QStringLiteral("Movies/Signal"), 1 },
                 { QStringLiteral("DCIM/Camera"), 3 } });
    DashboardPage page;
    page.refresh();
    const QStringList texts = labelTexts(page);
    QVERIFY(texts.contains(QStringLiteral("Pictures/Signal")));
    QVERIFY(texts.contains(QStringLiteral("Movies/Signal")));
    QVERIFY(texts.contains(QStringLiteral("Camera")));
}

// The warning sign comes with a status line and a tap explanation listing the files.
void TestDashboardPage::waitingDeletionsAreExplained()
{
    writeState({ { QStringLiteral("Pictures/eBay"), 3 } });
    StateStore state(SyncSession::stateFilePath());
    QVERIFY(state.load());
    PendingDeletion p;
    p.relativePath = QStringLiteral("Pictures/eBay/IMG_1.jpg");
    p.deletedOn = Side::Local;
    state.setPending(p);
    QVERIFY(state.save());
    SyncHistory history(SyncSession::historyFilePath());
    SyncResult ok;
    ok.success = true;
    ok.pendingDeletions = 1;
    QVERIFY(history.append(ok));

    DashboardPage page;
    page.refresh();
    QVERIFY2(page.statusLine().contains(QLatin1String("waiting for the next sync")),
             qPrintable(page.statusLine()));
    QVERIFY(labelTexts(page).contains(page.statusLine()));
    const QString details = page.statusDetails();
    QVERIFY(details.contains(QLatin1String("Pictures/eBay/IMG_1.jpg")));
    QVERIFY(details.contains(QLatin1String("deleted on the phone, will be deleted in Nextcloud")));
    QVERIFY(details.contains(QLatin1String("restore")));
}

// A failed sync shows the error in the explanation.
void TestDashboardPage::failedSyncIsExplained()
{
    SyncHistory history(SyncSession::historyFilePath());
    SyncResult failed;
    failed.errorMessage = QStringLiteral("Server not found.");
    QVERIFY(history.append(failed));
    DashboardPage page;
    page.refresh();
    QVERIFY(page.statusLine().contains(QLatin1String("failed")));
    QVERIFY(page.statusDetails().contains(QLatin1String("Server not found.")));
}

// Runs the tests offscreen with private, temporary settings and data.
int main(int argc, char *argv[])
{
    const QTemporaryDir home;
    qputenv("XDG_CONFIG_HOME", home.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", home.filePath(QStringLiteral("data")).toUtf8());
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    QApplication app(argc, argv);
    qputenv("PICSYNC_THEME", "light");
    app.setStyle(QStringLiteral("Fusion"));
    PicSync::Ui::applyTheme();
    QCoreApplication::setOrganizationName(QStringLiteral("PicSyncTest"));
    QCoreApplication::setApplicationName(QStringLiteral("PicSyncTest"));
    TestDashboardPage test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_dashboardpage.moc"
