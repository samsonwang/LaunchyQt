/*
LaunchyQt: catalog lock and update channel unit tests

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include <QtTest>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "CatalogLock.h"
#include "CatalogUpdateChannel.h"

using namespace launchy;

namespace {

// Spelled out here on purpose, not taken from the classes: the names on disk are
// the contract (docs/CATALOG_UPDATE_COMMAND.md documents them, a user's scheduled
// task and any leftover profile carry them), so the test has to fail when that
// contract changes -- asking CatalogLock where its lock is would only check the
// class against itself.
QString lockPath(const QString& configDirectory) {
    return QDir(configDirectory).filePath(QStringLiteral("catalog.lock"));
}

QString requestPath(const QString& configDirectory) {
    return QDir(configDirectory).filePath(QStringLiteral("catalog.update"));
}

bool writeFile(const QString& path, const QByteArray& contents) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(contents) == contents.size();
}

// A process id that cannot be running: far above every pid_max a system uses and
// above what Windows hands out, so the liveness check has to fail without the
// test having to kill something. The layout below is the one QLockFile writes:
// pid, process name, hostname, host id, boot id.
const char* const GHOST_LOCK = "2147483647\nnosuchprocess\n\n\n\n";

} // namespace

class TestCatalogUpdateChannel : public QObject {
    Q_OBJECT

private slots:
    // --- CatalogLock: the liveness beacon ---
    void freeDirectoryReportsFree();
    void takenLockIsHeldUntilReleased();
    void emptyDirectoryIsAnError();
    void ownerThatVanishedIsReclaimedImmediately();
#ifdef Q_OS_UNIX
    void ancientLockStillBelongsToItsLiveOwner();
#endif

    // --- CatalogUpdateChannel: the one-way request ---
    void postingIntoAnEmptyDirectoryFails();
    void newRequestIsReportedOnce();
    void requestFromAnEarlierSessionIsAdoptedAsHandled();
    void theSameNonceIsNeverReportedTwice();
};

void TestCatalogUpdateChannel::freeDirectoryReportsFree() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(CatalogLock::probe(dir.path()) == CatalogLock::State::Free);
    // Probing is a question, not a claim: it must not leave a lock behind for a
    // launcher that is starting right now to trip over.
    QVERIFY(!QFile::exists(lockPath(dir.path())));
}

void TestCatalogUpdateChannel::takenLockIsHeldUntilReleased() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    CatalogLock holder;
    QVERIFY(holder.tryTake(dir.path()));
    QVERIFY(holder.isHeld());
    QCOMPARE(holder.filePath(), lockPath(dir.path()));

    QVERIFY(CatalogLock::probe(dir.path()) == CatalogLock::State::Held);

    // Second owner for the same directory: SingleApplication makes this
    // unreachable in the launcher, the lock itself still has to refuse it.
    CatalogLock other;
    QVERIFY(!other.tryTake(dir.path()));
    QVERIFY(!other.isHeld());
}

void TestCatalogUpdateChannel::emptyDirectoryIsAnError() {
    // Nothing to point at means the configuration roots were not resolved; that
    // is a failure to report, not a "free" that would make the command skip.
    QVERIFY(CatalogLock::probe(QString()) == CatalogLock::State::Error);
}

void TestCatalogUpdateChannel::ownerThatVanishedIsReclaimedImmediately() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // What a crashed launcher leaves behind: a lock file whose owner is gone.
    // No 30 second wait, no manual cleanup -- QLockFile checks the pid (and the
    // process name, to survive pid reuse) before it looks at the file's age.
    QVERIFY(writeFile(lockPath(dir.path()), QByteArray(GHOST_LOCK)));

    QVERIFY(CatalogLock::probe(dir.path()) == CatalogLock::State::Free);

    CatalogLock holder;
    QVERIFY(holder.tryTake(dir.path()));
}

#ifdef Q_OS_UNIX
// The launcher keeps catalog.lock for days, so the default 30 second staleness
// rule has to be switched off on both sides: it calls any lock older than that
// left over by a crash, regardless of whether its owner still runs. On Unix the
// file is not held open, so nothing but this would stop the prober from taking a
// live lock away -- and then reporting "no instance" for every scheduled run.
// (Windows refuses the remove while the owner holds the file open, which is why
// this case only proves anything there.)
void TestCatalogUpdateChannel::ancientLockStillBelongsToItsLiveOwner() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    CatalogLock holder;
    QVERIFY(holder.tryTake(dir.path()));

    QVERIFY(QFileDevice::setFileTime(lockPath(dir.path()),
                                     QDateTime::currentDateTime().addSecs(-3600),
                                     QFileDevice::FileModificationTime));

    QVERIFY(CatalogLock::probe(dir.path()) == CatalogLock::State::Held);
}
#endif

void TestCatalogUpdateChannel::postingIntoAnEmptyDirectoryFails() {
    QVERIFY(!CatalogUpdateChannel::post(QString(), QStringLiteral("1-2")));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(!CatalogUpdateChannel::post(dir.path(), QString()));
}

// The command line writes, the launcher notices -- once, and without any
// acknowledgement going back.
void TestCatalogUpdateChannel::newRequestIsReportedOnce() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    CatalogUpdateChannel channel(dir.path());
    QSignalSpy requested(&channel, &CatalogUpdateChannel::requested);

    const QString nonce = CatalogUpdateChannel::newNonce();
    QVERIFY(CatalogUpdateChannel::post(dir.path(), nonce));

    QTRY_COMPARE_WITH_TIMEOUT(requested.count(), 1, 5000);
}

// A request that was already on disk when this process started belongs to an
// earlier session: that session's launcher was not running to serve it, and this
// startup is already the freshest state there is. Replaying it would only mean a
// second full rebuild right after the startup one.
void TestCatalogUpdateChannel::requestFromAnEarlierSessionIsAdoptedAsHandled() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QVERIFY(CatalogUpdateChannel::post(dir.path(), QStringLiteral("earlier-1")));
    QVERIFY(QFile::exists(requestPath(dir.path())));

    CatalogUpdateChannel channel(dir.path());
    QSignalSpy requested(&channel, &CatalogUpdateChannel::requested);

    // Only a new nonce counts from here on.
    QTest::qWait(300);
    QCOMPARE(requested.count(), 0);

    QVERIFY(CatalogUpdateChannel::post(dir.path(), QStringLiteral("later-2")));
    QTRY_COMPARE_WITH_TIMEOUT(requested.count(), 1, 5000);
}

// A rewrite with the same content must not start a second rebuild: the channel
// compares nonces, and the temporary file QSaveFile creates next to the target
// produces directory notifications of its own.
void TestCatalogUpdateChannel::theSameNonceIsNeverReportedTwice() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    CatalogUpdateChannel channel(dir.path());
    QSignalSpy requested(&channel, &CatalogUpdateChannel::requested);

    QVERIFY(CatalogUpdateChannel::post(dir.path(), QStringLiteral("only-1")));
    QTRY_COMPARE_WITH_TIMEOUT(requested.count(), 1, 5000);

    QVERIFY(CatalogUpdateChannel::post(dir.path(), QStringLiteral("only-1")));
    QTest::qWait(300);
    QCOMPARE(requested.count(), 1);
}

// QTEST_GUILESS_MAIN, not the QTEST_APPLESS_MAIN every other test uses: the
// channel is driven by QFileSystemWatcher, which needs a QCoreApplication to
// hatch its native notification backend at all ("Removable drive notification
// will not work if there is no QCoreApplication instance"). It is still
// headless -- no QApplication, no window system, no GUI DLL.
QTEST_GUILESS_MAIN(TestCatalogUpdateChannel)

#include "TestCatalogUpdateChannel.moc"
