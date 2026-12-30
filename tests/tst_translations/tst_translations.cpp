// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Peter Altenbernd
//
// Checks that the app's translations load for the phone languages they are
// meant for and that plurals and placeholders work.

#include <QCoreApplication>
#include <QLocale>
#include <QTest>
#include <QTranslator>

class TestTranslations : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // Every supported phone language finds its translation.
    void languageLoads_data();
    void languageLoads();
    // A language without translation falls back to English (no file found).
    void unknownLanguageFallsBack();
};

// Every supported phone language finds its translation (test data).
void TestTranslations::languageLoads_data()
{
    QTest::addColumn<QString>("locale");
    QTest::addColumn<QString>("syncNow");
    QTest::newRow("de") << "de_DE" << "Jetzt synchronisieren";
    QTest::newRow("de_AT") << "de_AT" << "Jetzt synchronisieren";
    QTest::newRow("en") << "en_GB" << "Sync now";
    QTest::newRow("fr") << "fr_FR" << "Synchroniser";
    QTest::newRow("fr_BE") << "fr_BE" << "Synchroniser";
    QTest::newRow("es") << "es_ES" << "Sincronizar ahora";
    QTest::newRow("it") << "it_IT" << "Sincronizza ora";
    QTest::newRow("pt_PT") << "pt_PT" << "Sincronizar agora";
    QTest::newRow("pt_BR") << "pt_BR" << "Sincronizar agora";
    QTest::newRow("nl") << "nl_NL" << "Nu synchroniseren";
    QTest::newRow("pl") << "pl_PL" << "Synchronizuj teraz";
    QTest::newRow("cs") << "cs_CZ" << "Synchronizovat nyní";
    QTest::newRow("sk") << "sk_SK" << "Synchronizovať teraz";
    QTest::newRow("sl") << "sl_SI" << "Sinhroniziraj zdaj";
    QTest::newRow("hr") << "hr_HR" << "Sinkroniziraj sada";
    QTest::newRow("hu") << "hu_HU" << "Szinkronizálás most";
    QTest::newRow("ro") << "ro_RO" << "Sincronizează acum";
    QTest::newRow("bg") << "bg_BG" << "Синхронизиране сега";
    QTest::newRow("el") << "el_GR" << "Συγχρονισμός τώρα";
    QTest::newRow("sv") << "sv_SE" << "Synka nu";
    QTest::newRow("da") << "da_DK" << "Synkroniser nu";
    QTest::newRow("nb") << "nb_NO" << "Synkroniser nå";
    QTest::newRow("fi") << "fi_FI" << "Synkronoi nyt";
    QTest::newRow("et") << "et_EE" << "Sünkrooni kohe";
    QTest::newRow("lv") << "lv_LV" << "Sinhronizēt tagad";
    QTest::newRow("lt") << "lt_LT" << "Sinchronizuoti dabar";
    QTest::newRow("uk") << "uk_UA" << "Синхронізувати";
    QTest::newRow("ru") << "ru_RU" << "Синхронизировать";
}

// Every supported phone language finds its translation; plurals keep the number.
void TestTranslations::languageLoads()
{
    QFETCH(QString, locale);
    QFETCH(QString, syncNow);
    QTranslator translator;
    QVERIFY2(translator.load(QLocale(locale), QStringLiteral("picsync"), QStringLiteral("_"),
                             QStringLiteral(":/i18n")),
             qPrintable(locale));
    QCOMPARE(translator.translate("PicSync::DashboardPage", "Sync now"), syncNow);
    for (int n : { 1, 2, 5, 22 }) {
        const QString text = translator.translate("PicSync::DashboardPage", "%n file(s) · %1",
                                                  nullptr, n);
        QVERIFY2(text.contains(QStringLiteral("%n")) && text.contains(QStringLiteral("%1")),
                 qPrintable(locale + QLatin1Char(' ') + text));
    }
    const QString version = translator.translate(
        "PicSync::SettingsPage",
        "Version %1<br>© 2026 Peter Altenbernd<br>Licence: GNU General Public License v3.0 or "
        "later<br>Built with Qt %2.");
    QCOMPARE(version.count(QStringLiteral("<br>")), 3);
}

// A language without translation falls back to English (no file found).
void TestTranslations::unknownLanguageFallsBack()
{
    QTranslator translator;
    QVERIFY(!translator.load(QLocale(QStringLiteral("ja_JP")), QStringLiteral("picsync"),
                             QStringLiteral("_"), QStringLiteral(":/i18n")));
}

QTEST_GUILESS_MAIN(TestTranslations)
#include "tst_translations.moc"
