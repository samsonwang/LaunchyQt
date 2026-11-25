/*
LaunchyQt: Everything plugin unit tests

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

The plugin's Windows half (the SDK DLL, the IPC query) cannot be tested here:
it needs Everything running and the SDK's DLL to be present. Everything that
decides WHICH hits become items -- the query gate, the query text, the folder
filter, the dedupe against the catalog -- is plain Qt logic and lives in
EverythingQuery.cpp, which is what this file drives.
*/

#include <QtTest>

#include <QString>
#include <QStringList>

#include "PluginInterface/CatalogItem.h"

#include "Plugins/Everything/EverythingQuery.h"

using namespace launchy;

namespace {

EverythingHit hit(const QString& path, bool isFolder) {
    EverythingHit item;
    item.fullPath = path;
    item.isFolder = isFolder;
    return item;
}

QStringList shortNames(const QList<CatItem>& items) {
    QStringList names;
    for (const CatItem& item : items) {
        names.append(item.shortName);
    }
    return names;
}

} // namespace

class TestEverything : public QObject {
    Q_OBJECT

private slots:
    void shouldQuerySkipsEmptyShortAndDisabled();
    void shouldQuerySkipsArgumentSegments();
    void shouldQuerySkipsTextAlreadyBrowsedAsAPath();
    void buildQueryTrimsSurroundingSpaceOnly();
    void toCatalogItemsCapsTheListAndStampsTheOwner();
    void toCatalogItemsAppliesTheFolderFilter();
    void appendUniqueComparesTheNormalizedPath();
};

void TestEverything::shouldQuerySkipsEmptyShortAndDisabled() {
    EverythingSettings settings;

    QVERIFY(!EverythingQuery::shouldQuery(QString(), 1, settings));
    QVERIFY(!EverythingQuery::shouldQuery(QStringLiteral("   "), 1, settings));
    // One letter would match half the disk; the default floor is two.
    QVERIFY(!EverythingQuery::shouldQuery(QStringLiteral("r"), 1, settings));
    QVERIFY(EverythingQuery::shouldQuery(QStringLiteral("re"), 1, settings));
    // Surrounding space is trimmed before the length is judged.
    QVERIFY(EverythingQuery::shouldQuery(QStringLiteral("  re  "), 1, settings));

    settings.minQueryLength = 5;
    QVERIFY(!EverythingQuery::shouldQuery(QStringLiteral("four"), 1, settings));
    QVERIFY(EverythingQuery::shouldQuery(QStringLiteral("five5"), 1, settings));

    // 0 results is the "off" switch that keeps the plugin loaded.
    EverythingSettings disabled;
    disabled.maxResults = 0;
    QVERIFY(!EverythingQuery::shouldQuery(QStringLiteral("report"), 1, disabled));
}

void TestEverything::shouldQuerySkipsArgumentSegments() {
    EverythingSettings settings;

    QVERIFY(EverythingQuery::shouldQuery(QStringLiteral("report"), 1, settings));
    // "cmd <tab> dir": the last segment is an argument for the command picked in
    // the first one, so file hits would only compete with its suggestions.
    QVERIFY(!EverythingQuery::shouldQuery(QStringLiteral("report"), 2, settings));

    settings.queryAfterTab = true;
    QVERIFY(EverythingQuery::shouldQuery(QStringLiteral("report"), 2, settings));
}

void TestEverything::shouldQuerySkipsTextAlreadyBrowsedAsAPath() {
    QVERIFY(EverythingQuery::looksLikeAbsolutePath(QStringLiteral("C:\\Users\\me")));
    QVERIFY(EverythingQuery::looksLikeAbsolutePath(QStringLiteral("C:/Users/me")));
    QVERIFY(EverythingQuery::looksLikeAbsolutePath(QStringLiteral("\\\\server\\share")));
    QVERIFY(EverythingQuery::looksLikeAbsolutePath(QStringLiteral("C:")));
    QVERIFY(EverythingQuery::looksLikeAbsolutePath(QStringLiteral("~/documents")));

    // A URL only looks like a path because of its slashes.
    QVERIFY(!EverythingQuery::looksLikeAbsolutePath(QStringLiteral("http://example.com")));
    QVERIFY(!EverythingQuery::looksLikeAbsolutePath(QStringLiteral("report")));
    QVERIFY(!EverythingQuery::looksLikeAbsolutePath(QStringLiteral("annual report")));

    EverythingSettings settings;
    QVERIFY(!EverythingQuery::shouldQuery(QStringLiteral("C:\\Users\\me\\a.txt"), 1, settings));
    QVERIFY(EverythingQuery::shouldQuery(QStringLiteral("annual report"), 1, settings));
}

void TestEverything::buildQueryTrimsSurroundingSpaceOnly() {
    QCOMPARE(EverythingQuery::buildQuery(QStringLiteral("  report  ")),
             QStringLiteral("report"));
    // Everything's own operators are the point of passing the text through.
    QCOMPARE(EverythingQuery::buildQuery(QStringLiteral(" *.cpp | *.h ")),
             QStringLiteral("*.cpp | *.h"));
    QCOMPARE(EverythingQuery::buildQuery(QStringLiteral("\"foo bar\"")),
             QStringLiteral("\"foo bar\""));
}

void TestEverything::toCatalogItemsCapsTheListAndStampsTheOwner() {
    EverythingSettings settings;
    settings.maxResults = 2;
    settings.usage = 500;

    QList<EverythingHit> hits;
    hits << hit(QStringLiteral("C:\\Data\\report.docx"), false)
         << hit(QStringLiteral("C:\\Data\\notes.txt"), false)
         << hit(QStringLiteral("C:\\Data\\extra.bin"), false);

    const QList<CatItem> items =
        EverythingQuery::toCatalogItems(hits, QStringLiteral("Everything"), settings);

    QCOMPARE(items.size(), 2);
    QCOMPARE(items.at(0).shortName, QStringLiteral("report.docx"));
    QCOMPARE(items.at(0).fullPath, QStringLiteral("C:\\Data\\report.docx"));
    // The path doubles as the icon source: IconExtractor reads the shell icon
    // from the file itself, which is what makes the rows look like Explorer's.
    QCOMPARE(items.at(0).iconPath, items.at(0).fullPath);
    QCOMPARE(items.at(0).pluginName, QStringLiteral("Everything"));
    // Usage is what puts a plugin result above catalog items: rankBefore() only
    // honours it in its last branch, and only when both sides agree on the name.
    QCOMPARE(items.at(0).usage, 500);
    // The extension stays part of the name so .txt and .docx stay apart.
    QVERIFY(items.at(0).searchName.contains(QStringLiteral(".docx")));
}

void TestEverything::toCatalogItemsAppliesTheFolderFilter() {
    QList<EverythingHit> hits;
    hits << hit(QStringLiteral("C:\\Data\\report.docx"), false)
         << hit(QStringLiteral("C:\\Data\\archive"), true)
         << hit(QStringLiteral("C:\\Data\\notes.txt"), false);

    EverythingSettings settings;
    QCOMPARE(shortNames(EverythingQuery::toCatalogItems(hits, QStringLiteral("Everything"), settings)),
             QStringList({ QStringLiteral("report.docx"), QStringLiteral("archive"),
                           QStringLiteral("notes.txt") }));

    settings.includeFolders = false;
    QCOMPARE(shortNames(EverythingQuery::toCatalogItems(hits, QStringLiteral("Everything"), settings)),
             QStringList({ QStringLiteral("report.docx"), QStringLiteral("notes.txt") }));
}

void TestEverything::appendUniqueComparesTheNormalizedPath() {
    QList<CatItem> results;
    results << CatItem(QStringLiteral("C:\\Data\\report.docx"),
                       QStringLiteral("report.docx"), QString(), QString());

    QList<CatItem> items;
    // Same file, different separators and case: the catalog already has it.
    items << CatItem(QStringLiteral("c:/data/REPORT.docx"),
                     QStringLiteral("REPORT.docx"), QStringLiteral("Everything"), QString());
    items << CatItem(QStringLiteral("C:\\Data\\new.txt"),
                     QStringLiteral("new.txt"), QStringLiteral("Everything"), QString());

    EverythingQuery::appendUnique(results, items);

    QCOMPARE(results.size(), 2);
    QCOMPARE(results.at(0).shortName, QStringLiteral("report.docx"));
    QCOMPARE(results.at(1).fullPath, QStringLiteral("C:\\Data\\new.txt"));
    QCOMPARE(results.at(1).pluginName, QStringLiteral("Everything"));
}

QTEST_APPLESS_MAIN(TestEverything)

#include "TestEverything.moc"
