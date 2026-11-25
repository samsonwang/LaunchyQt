/*
LaunchyQt: daily catalog rebuild schedule unit tests

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include <QtTest>

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QTime>

#include "Core/CatalogSchedule.h"
#include "Core/OptionItem.h"

using namespace launchy;

namespace {

// A fixed date keeps the expectations readable and independent of the day the
// suite runs on. Nothing in the rule cares about the year.
const QDate DAY(2026, 11, 22);
const QDate PREVIOUS_DAY(2026, 11, 21);

QDateTime at(const QDate& date, int hour, int minute, int second = 0) {
    return QDateTime(date, QTime(hour, minute, second));
}

// The last instant that still counts as the scheduled moment for a given target.
QDateTime windowEnd(const QDate& date, int hour, int minute) {
    return at(date, hour, minute).addSecs(REBUILD_TIME_SLACK_SECONDS);
}

} // namespace

class TestCatalogSchedule : public QObject {
    Q_OBJECT

private slots:
    // --- parseRebuildTime ---
    void paddedTimeIsParsed();
    void unpaddedTimeIsParsed();
    void surroundingWhitespaceIsIgnored();
    void garbageIsInvalid();
    void outOfRangeIsInvalid();
    void defaultSettingIsAParsableTime();

    // --- dailyRebuildTarget: the instant a target names ---
    void targetInstantIsOnTheSameDay();
    void targetInstantIsInvalidWithoutInputs();

    // --- dailyRebuildDue: a moment, not a debt ---
    void notDueBeforeTheTarget();
    void dueExactlyAtTheTarget();
    void dueInsideTheWindow();
    void missedAtTheEndOfTheWindow();
    void missedLaterTheSameDay();
    void windowIsWiderThanOnePoll();

    // --- what counts as "already done today" ---
    void buildInsideTheWindowSatisfiesIt();
    void buildJustBeforeTheTargetDoesNotCount();
    void buildFromThePreviousDayDoesNotSatisfyToday();

    // --- inputs that must never fire ---
    void invalidTargetNeverFires();
    void invalidClockNeverFires();

    // --- midnight is a legal target ---
    void midnightTargetFiresAtMidnight();
    void midnightTargetIsSatisfiedByTodaysBuild();
};

void TestCatalogSchedule::paddedTimeIsParsed() {
    QCOMPARE(parseRebuildTime("04:00"), QTime(4, 0));
    QCOMPARE(parseRebuildTime("23:59"), QTime(23, 59));
}

// A hand-edited ini is the only source of an unpadded time (the dialog always
// writes HH:mm); it must still work rather than silently disable the schedule.
void TestCatalogSchedule::unpaddedTimeIsParsed() {
    QCOMPARE(parseRebuildTime("4:00"), QTime(4, 0));
    QCOMPARE(parseRebuildTime("4:05"), QTime(4, 5));
}

void TestCatalogSchedule::surroundingWhitespaceIsIgnored() {
    QCOMPARE(parseRebuildTime(" 19:40 "), QTime(19, 40));
}

void TestCatalogSchedule::garbageIsInvalid() {
    QVERIFY(!parseRebuildTime(QString()).isValid());
    QVERIFY(!parseRebuildTime("").isValid());
    QVERIFY(!parseRebuildTime("abc").isValid());
    QVERIFY(!parseRebuildTime("4").isValid());
    QVERIFY(!parseRebuildTime("04:00:00").isValid());
}

void TestCatalogSchedule::outOfRangeIsInvalid() {
    // Out of range must not wrap around into a different time of day.
    QVERIFY(!parseRebuildTime("24:00").isValid());
    QVERIFY(!parseRebuildTime("04:60").isValid());
    QVERIFY(!parseRebuildTime("-1:00").isValid());
}

// The constant and the parser have to agree, or switching the feature on
// would leave it enabled and permanently silent.
void TestCatalogSchedule::defaultSettingIsAParsableTime() {
    QVERIFY(parseRebuildTime(OPTION_REBUILDSCHEDULE_TIME_DEFAULT).isValid());
}

// The widget keeps this instant as the debt it owes, so it has to be the same
// one dailyRebuildDue() compares against -- including the two extremes, where
// an off-by-one in the offset arithmetic would hide.
void TestCatalogSchedule::targetInstantIsOnTheSameDay() {
    QCOMPARE(dailyRebuildTarget(DAY, QTime(4, 0)), at(DAY, 4, 0));
    QCOMPARE(dailyRebuildTarget(DAY, QTime(0, 0)), at(DAY, 0, 0));
    QCOMPARE(dailyRebuildTarget(DAY, QTime(23, 59)), at(DAY, 23, 59));
}

void TestCatalogSchedule::targetInstantIsInvalidWithoutInputs() {
    QVERIFY(!dailyRebuildTarget(DAY, QTime()).isValid());
    QVERIFY(!dailyRebuildTarget(QDate(), QTime(4, 0)).isValid());
}

void TestCatalogSchedule::notDueBeforeTheTarget() {
    QVERIFY(!dailyRebuildDue(at(DAY, 3, 59, 59), QTime(4, 0), QDateTime()));
}

void TestCatalogSchedule::dueExactlyAtTheTarget() {
    QVERIFY(dailyRebuildDue(at(DAY, 4, 0, 0), QTime(4, 0), QDateTime()));
}

// A tick the event loop delivered late still counts, up to the last second of
// the window. Without that slack a 60 second poll could drift past the whole
// minute and the day would be lost for no reason.
void TestCatalogSchedule::dueInsideTheWindow() {
    QVERIFY(dailyRebuildDue(at(DAY, 4, 0, 30), QTime(4, 0), QDateTime()));
    QVERIFY(dailyRebuildDue(at(DAY, 4, 1, 59), QTime(4, 0), QDateTime()));
    QVERIFY(dailyRebuildDue(windowEnd(DAY, 4, 0).addSecs(-1), QTime(4, 0), QDateTime()));
}

void TestCatalogSchedule::missedAtTheEndOfTheWindow() {
    QVERIFY(!dailyRebuildDue(windowEnd(DAY, 4, 0), QTime(4, 0), QDateTime()));
}

// The rule this feature is built on: a moment that went by unobserved is not
// replayed. Launchy started at 09:12, or a laptop that woke up at 09:00, does
// not rebuild because 04:00 was missed -- the catalog is rebuilt on start
// anyway, and tomorrow's 04:00 comes around soon enough.
void TestCatalogSchedule::missedLaterTheSameDay() {
    QVERIFY(!dailyRebuildDue(at(DAY, 5, 0), QTime(4, 0), QDateTime()));
    QVERIFY(!dailyRebuildDue(at(DAY, 9, 12), QTime(4, 0), QDateTime()));
    QVERIFY(!dailyRebuildDue(at(DAY, 23, 59, 59), QTime(4, 0), QDateTime()));
}

// The caller polls once a minute, so a window narrower than a poll would skip
// whole days at random. The widget's interval lives in the widget, but this
// lower bound is enough to catch a window shrunk to nothing.
void TestCatalogSchedule::windowIsWiderThanOnePoll() {
    QVERIFY(REBUILD_TIME_SLACK_SECONDS >= 60);
}

// Any rebuild that finished after the target satisfies the day -- F5, the tray,
// the interval timer, the startup rebuild. Here a startup rebuild at 04:00:10
// silences the tick at 04:00:40.
void TestCatalogSchedule::buildInsideTheWindowSatisfiesIt() {
    QVERIFY(!dailyRebuildDue(at(DAY, 4, 0, 40), QTime(4, 0), at(DAY, 4, 0, 10)));
    QVERIFY(!dailyRebuildDue(at(DAY, 4, 0, 40), QTime(4, 0), at(DAY, 4, 0, 0)));
}

// An F5 at 03:59 saw a slightly older disk, so it cannot satisfy a 04:00
// target -- otherwise a manual rescan just before the schedule would silence
// the schedule for the whole day.
void TestCatalogSchedule::buildJustBeforeTheTargetDoesNotCount() {
    QVERIFY(dailyRebuildDue(at(DAY, 4, 0, 10), QTime(4, 0), at(DAY, 3, 59)));
}

void TestCatalogSchedule::buildFromThePreviousDayDoesNotSatisfyToday() {
    QVERIFY(dailyRebuildDue(at(DAY, 4, 0, 10), QTime(4, 0), at(PREVIOUS_DAY, 23, 30)));
}

void TestCatalogSchedule::invalidTargetNeverFires() {
    // This is the "schedule disabled" path a corrupt time falls into: it must
    // not rebuild once a minute.
    QVERIFY(!dailyRebuildDue(at(DAY, 12, 0), QTime(), QDateTime()));
}

void TestCatalogSchedule::invalidClockNeverFires() {
    QVERIFY(!dailyRebuildDue(QDateTime(), QTime(4, 0), QDateTime()));
}

void TestCatalogSchedule::midnightTargetFiresAtMidnight() {
    // Late on the previous day the target belongs to that day, which a build at
    // its own midnight already satisfied...
    const QDateTime previousBuild = at(PREVIOUS_DAY, 0, 0);
    QVERIFY(!dailyRebuildDue(at(PREVIOUS_DAY, 23, 59, 59), QTime(0, 0), previousBuild));
    // ...and midnight is exactly the moment the next day's target is reached.
    QVERIFY(dailyRebuildDue(at(DAY, 0, 0, 0), QTime(0, 0), previousBuild));
    QVERIFY(dailyRebuildDue(at(DAY, 0, 0, 40), QTime(0, 0), previousBuild));
}

void TestCatalogSchedule::midnightTargetIsSatisfiedByTodaysBuild() {
    QVERIFY(!dailyRebuildDue(at(DAY, 0, 0, 30), QTime(0, 0), at(DAY, 0, 0)));
    QVERIFY(dailyRebuildDue(at(DAY, 0, 0, 30), QTime(0, 0), at(PREVIOUS_DAY, 23, 59)));
}

QTEST_APPLESS_MAIN(TestCatalogSchedule)

#include "TestCatalogSchedule.moc"
