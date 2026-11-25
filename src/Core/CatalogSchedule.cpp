/*
LaunchyQt
Copyright (C) 2018 Samson Wang

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program. If not, see <http://www.gnu.org/licenses/>.
*/

#include "CatalogSchedule.h"

namespace launchy {

QTime parseRebuildTime(const QString& text) {
    const QString trimmed = text.trimmed();
    // "HH:mm" is what the options dialog writes. "H:mm" only so that a
    // hand-edited ini is honoured instead of silently disabling the schedule.
    QTime time = QTime::fromString(trimmed, QStringLiteral("HH:mm"));
    if (!time.isValid()) {
        time = QTime::fromString(trimmed, QStringLiteral("H:mm"));
    }
    return time;
}

QDateTime dailyRebuildTarget(const QDate& date, const QTime& time) {
    if (!date.isValid() || !time.isValid()) {
        return QDateTime();
    }

    // Midnight plus the target's offset, rather than QDateTime(date, time): on
    // the day a daylight-saving rule skips the target hour that constructor
    // returns an invalid QDateTime, and the rebuild would be silently skipped
    // for the whole day. Adding an offset always lands on a real instant -- on
    // such a day it is an hour later in wall-clock terms, which is exactly when
    // the target hour would have happened.
    return QDateTime(date, QTime(0, 0)).addMSecs(time.msecsSinceStartOfDay());
}

bool dailyRebuildDue(const QDateTime& now, const QTime& target, const QDateTime& lastBuild) {
    if (!now.isValid() || !target.isValid()) {
        return false;
    }

    const QDateTime todayTarget = dailyRebuildTarget(now.date(), target);
    if (!todayTarget.isValid()) {
        return false;
    }

    // The window is the whole rule. Before it there is nothing to do; after it
    // the moment has been missed and is not replayed -- not at 09:12 when the
    // machine finally boots, not when a suspended laptop wakes up. The catalog
    // is rebuilt on start anyway, so waiting for the next day is harmless.
    if (now < todayTarget) {
        return false;
    }
    if (now >= todayTarget.addSecs(REBUILD_TIME_SLACK_SECONDS)) {
        return false;
    }

    // Already satisfied by any rebuild -- scheduled, F5, tray, startup -- that
    // finished at or after the target. This is also why a rebuild a minute
    // before the target does not count: it saw a slightly older disk.
    return !lastBuild.isValid() || lastBuild < todayTarget;
}

} // namespace launchy
