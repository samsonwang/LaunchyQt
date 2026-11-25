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

#include "CatalogLock.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QLockFile>

namespace launchy {
namespace {

CatalogLock::State stateFromError(QLockFile::LockError error) {
    switch (error) {
    case QLockFile::NoError:
        return CatalogLock::State::Free;
    case QLockFile::LockFailedError:
        // The only error that means "somebody else owns it": tryLock() already
        // deleted and retried a lock whose owner is gone (dead PID, another
        // boot, or a process name mismatch), so reaching this means a live
        // process, or a lock file this process may not inspect.
        return CatalogLock::State::Held;
    case QLockFile::PermissionError:
    case QLockFile::UnknownError:
        break;
    }
    return CatalogLock::State::Error;
}

} // namespace

CatalogLock::CatalogLock() {
}

CatalogLock::~CatalogLock() {
    // QLockFile deletes the file in its own destructor, which is what releases
    // the lock -- no explicit unlock needed, and none wanted: a crash that skips
    // this destructor leaves a lock the next prober reclaims immediately.
}

QString CatalogLock::lockFilePath(const QString& configDirectory) {
    // QDir::filePath() rather than concatenation: the callers hand over
    // SettingsManager::configDirectory(), which carries a trailing separator,
    // but a test or a future caller may not.
    return QDir(configDirectory).filePath(QStringLiteral("catalog.lock"));
}

bool CatalogLock::tryTake(const QString& configDirectory) {
    m_lock.reset();
    m_filePath.clear();
    if (configDirectory.isEmpty()) {
        return false;
    }

    // The owner prepares its own home: SettingsManager flushes a new profile's
    // ini when the process exits, so on the very first run of a profile the
    // directory may not exist yet, and a lock can only be created next to it.
    // Creating it here is what the launcher would do anyway when it saves.
    QDir().mkpath(configDirectory);

    const QString path = lockFilePath(configDirectory);
    std::unique_ptr<QLockFile> lock(new QLockFile(path));
    lock->setStaleLockTime(0);
    if (!lock->tryLock(0)) {
        return false;
    }

    m_lock = std::move(lock);
    m_filePath = path;
    return true;
}

CatalogLock::State CatalogLock::probe(const QString& configDirectory) {
    if (configDirectory.isEmpty()) {
        return State::Error;
    }

    // A directory that does not exist cannot have an owner: no launcher ever ran
    // for this profile. Report "free" instead of creating anything -- a probe
    // must not leave a configuration directory behind, and the settings that
    // would create it are only flushed when a process exits.
    if (!QFileInfo(configDirectory).isDir()) {
        return State::Free;
    }

    const QString path = lockFilePath(configDirectory);
    QLockFile lock(path);
    lock.setStaleLockTime(0);
    if (lock.tryLock(0)) {
        // Nobody held it. Hand it straight back: the prober must not walk away
        // owning a lock that a starting GUI would then fail to take.
        lock.unlock();
        return State::Free;
    }

    const State state = stateFromError(lock.error());
    if (state == State::Error) {
        qWarning("CatalogLock: %s is unusable, QLockFile error %d",
                 qPrintable(path), int(lock.error()));
    }
    return state;
}

bool CatalogLock::isHeld() const {
    return m_lock && m_lock->isLocked();
}

QString CatalogLock::filePath() const {
    return m_filePath;
}

} // namespace launchy
