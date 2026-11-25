/*
LaunchyQt

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include <memory>

#include <QString>
#include <QtGlobal>

class QLockFile;

namespace launchy {

// The liveness beacon of one configuration directory: the GUI holds
// `catalog.lock` for its whole lifetime and `launchy --update-catalog` only asks
// whether somebody holds it.
//
// It is not a write lock. catalog.json has exactly one writer -- the GUI -- and
// that comes from the single-instance rule (SingleApplication), not from this
// file. What is answered here is "is a GUI alive for this configuration
// directory?", which is why the prober treats a live holder as a plain answer
// and never as a conflict to resolve.
//
// staleLockTime is 0 on BOTH sides, and that is not a detail. QLockFile's
// default (30 s) serves short-lived locks: any lock file older than that is
// reported as left behind by a crash, regardless of whether its owner still
// runs. A GUI keeps this one for days, so with the default the prober would
// delete a live lock on Unix, take it, and conclude "no instance" -- exactly the
// failure this feature exists to avoid. Qt's own class documentation asks
// long-lived holders to set 0, and the value that decides is the prober's, so
// both objects set it. Cost: a lock left behind on a configuration directory
// shared over the network by several machines is never reclaimed, because its
// PID cannot be checked from here.
class CatalogLock {
public:
    // The answer the command line needs.
    enum class State {
        Held, // somebody owns it: a GUI is running
        Free, // nobody owns it: no GUI for this configuration directory
        Error // the lock file could not be created or read at all
    };

    CatalogLock();
    ~CatalogLock();
    Q_DISABLE_COPY(CatalogLock)

    // Where the lock of a configuration directory lives -- the ONE place that
    // spells the file name. Public because the command line names the file in
    // its log without ever taking it, and the launcher names it in a warning:
    // both have to agree with what tryTake() and probe() actually touch, and a
    // second literal in either of them is how that agreement rots.
    static QString lockFilePath(const QString& configDirectory);

    // Take it and keep it until destruction -- what the GUI does. False means
    // another process holds it (or the directory is unusable); that is not fatal
    // for the caller, it only means scheduled updates cannot be delivered here.
    bool tryTake(const QString& configDirectory);

    // Ask without keeping it -- what the command line does. A successful take is
    // released again immediately, so a probe never leaves an owned lock behind.
    static State probe(const QString& configDirectory);

    bool isHeld() const;
    // The file this object takes, or took. Empty until tryTake() succeeded --
    // QLockFile only grew fileName() in Qt 5.14, and this project is pinned to
    // 5.12.
    QString filePath() const;

private:
    std::unique_ptr<QLockFile> m_lock;
    QString m_filePath;
};

} // namespace launchy
