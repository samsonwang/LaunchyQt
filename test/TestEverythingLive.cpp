/*
LaunchyQt: Everything plugin live test

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

The "live" half of the Everything plugin: it loads the SDK DLL and talks to a
running Everything client. Both are optional on a given machine, so every step
that depends on them skips rather than fails -- an unprepared machine is not a
broken build.

QTEST_GUILESS_MAIN, not QTEST_APPLESS_MAIN: EverythingApi locates the DLL
relative to QCoreApplication::applicationDirPath(), which needs an instance.
*/

#include <QtTest>

#include <QElapsedTimer>
#include <QString>

#include "Plugins/Everything/EverythingApi.h"
#include "Plugins/Everything/EverythingQuery.h"

using namespace launchy;

class TestEverythingLive : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void everythingAnswersOnIpc();
    void queryReturnsIndexedFiles();

private:
    EverythingApi m_api;
};

void TestEverythingLive::initTestCase() {
    // An empty configuration path is the auto-detection the plugin uses.
    if (!m_api.load(QString())) {
        QSKIP("Everything64.dll not found - the Everything SDK is not installed here");
    }
    qInfo() << "TestEverythingLive, dll:" << m_api.dllPath()
            << "version:" << m_api.version();
}

void TestEverythingLive::everythingAnswersOnIpc() {
    QString error;
    if (!m_api.isEverythingRunning(&error)) {
        // Most often: the client is not running, or it runs as administrator and
        // UIPI drops the query window message from this process.
        QSKIP(qPrintable(QStringLiteral("Everything does not answer IPC: %1").arg(error)));
    }
    QVERIFY(error.isEmpty());
}

void TestEverythingLive::queryReturnsIndexedFiles() {
    EverythingSettings settings;
    settings.maxResults = 5;

    QElapsedTimer timer;
    timer.start();

    QList<EverythingHit> hits;
    QString error;
    QVERIFY2(m_api.query(QStringLiteral("Everything64.dll"), settings, &hits, &error),
             qPrintable(error));

    // The DLL has to be indexed by Everything for this to say anything; a client
    // with an empty index is a legitimate state, not a failure.
    qInfo() << "TestEverythingLive, query took" << timer.elapsed() << "ms, hits:" << hits.size();
    if (hits.isEmpty()) {
        QSKIP("Everything is running but its index holds nothing for this name");
    }

    QVERIFY(hits.size() <= settings.maxResults);
    QVERIFY(!hits.first().fullPath.isEmpty());
    QVERIFY(hits.first().fullPath.endsWith(QStringLiteral("Everything64.dll"), Qt::CaseInsensitive));
    QVERIFY(!hits.first().isFolder);
}

QTEST_GUILESS_MAIN(TestEverythingLive)

#include "TestEverythingLive.moc"
