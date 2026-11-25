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

#pragma once

#include <QDateTime>
#include <QString>
#include <QTime>

namespace launchy {

// The daily rebuild schedule. Every function here is pure, which is the reason
// they live in Core instead of LaunchyWidget: the rule is the only part worth a
// unit test, and in Core it needs neither a QApplication nor the widget.
//
// The rule is a MOMENT, not a debt: only the tick that lands on the target may
// start the rebuild, so a day nobody watched -- Launchy started at 09:12, a
// machine that woke up in the morning -- stays missed. There is no catch-up,
// and the catalog is rebuilt on every start anyway.
//
// What the moment does create is a small debt: if the rebuild cannot start
// right then (the user is at the keyboard and the idle rule vetoes it), the
// caller keeps the target and retries on later ticks. That debt belongs to the
// day it was armed on and dies at midnight; it is never transferred to the next
// day's target.

// Read the schedule time out of its settings string ("HH:mm", what the options
// dialog writes). Anything unparsable comes back as an invalid QTime, which
// dailyRebuildDue() treats as "no target today".
QTime parseRebuildTime(const QString& text);

// The instant `target` names on `date`, invalid when either argument is. The
// caller keeps the one it saw arrive so that a rebuild vetoed for lack of idle
// time stays owed (see LaunchyWidget::m_dailyRebuildOwed).
QDateTime dailyRebuildTarget(const QDate& date, const QTime& time);

// How long after the target a tick may still count as the scheduled one. Two
// polls: the caller ticks once a minute, so one poll of slack already covers a
// tick the event loop delivered late, and the second keeps that true when a
// single tick is skipped. Hours of lateness -- a start in the morning, a wake
// from suspend -- fall far outside it, which is the whole point.
const int REBUILD_TIME_SLACK_SECONDS = 2 * 60;

// True when `now` is inside the target's window on now's date -- from the
// target up to REBUILD_TIME_SLACK_SECONDS after it -- and no rebuild has
// completed since the target. An invalid `lastBuild` (nothing built yet)
// counts as "never built". Outside the window the answer is always false,
// however stale the catalog is.
//
// `now` and `lastBuild` are local wall-clock times, which is what the caller
// has: QDateTime::currentDateTime() and the ISO string it stored.
bool dailyRebuildDue(const QDateTime& now, const QTime& target, const QDateTime& lastBuild);

} // namespace launchy
