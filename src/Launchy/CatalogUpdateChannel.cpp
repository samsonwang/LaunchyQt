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

#include "CatalogUpdateChannel.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileSystemWatcher>
#include <QSaveFile>

namespace launchy {
namespace {

QString readNonce(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll()).trimmed();
}

} // namespace

QString CatalogUpdateChannel::requestFilePath(const QString& configDirectory) {
    // QDir::filePath() tolerates a missing trailing separator, which the callers
    // (SettingsManager::configDirectory() has one, tests may not) do not agree on.
    return QDir(configDirectory).filePath(QStringLiteral("catalog.update"));
}

CatalogUpdateChannel::CatalogUpdateChannel(const QString& configDirectory, QObject* parent)
    : QObject(parent),
      m_watcher(nullptr),
      m_configDirectory(configDirectory) {
    m_handledNonce = readNonce(requestFilePath(m_configDirectory));

    if (m_configDirectory.isEmpty() || !QDir(m_configDirectory).exists()) {
        return;
    }

    m_watcher = new QFileSystemWatcher(this);
    // The directory, not the file: on Windows a single-file watch is lost as
    // soon as QSaveFile replaces the file, and the request would be missed
    // exactly once per write. A directory watch survives the replacement and
    // also fires for the temporary file QSaveFile creates next to the target.
    if (!m_watcher->addPath(m_configDirectory)) {
        qWarning("CatalogUpdateChannel: cannot watch %s, scheduled updates will be ignored",
                 qPrintable(m_configDirectory));
    }
    connect(m_watcher, &QFileSystemWatcher::directoryChanged,
            this, &CatalogUpdateChannel::onConfigDirectoryChanged);
}

CatalogUpdateChannel::~CatalogUpdateChannel() {
}

bool CatalogUpdateChannel::post(const QString& configDirectory, const QString& nonce) {
    if (configDirectory.isEmpty() || nonce.isEmpty()) {
        return false;
    }

    // Atomic on purpose: the GUI may be reading the file at any moment, and a
    // half-written nonce would be adopted as the baseline and never served.
    QSaveFile file(requestFilePath(configDirectory));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    const QByteArray payload = nonce.toUtf8();
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

QString CatalogUpdateChannel::newNonce() {
    return QStringLiteral("%1-%2")
        .arg(QDateTime::currentMSecsSinceEpoch())
        .arg(QCoreApplication::applicationPid());
}

void CatalogUpdateChannel::onConfigDirectoryChanged() {
    const QString nonce = readNonce(requestFilePath(m_configDirectory));
    if (nonce.isEmpty() || nonce == m_handledNonce) {
        // Either the write is still in flight, or this is the second
        // directoryChanged of a replacement already accounted for: one request
        // is one rebuild, and nothing retries a missed one.
        return;
    }

    // Account for it before emitting: the slot rebuilds, and any duplicate
    // notification for the same write must not start a second rebuild.
    m_handledNonce = nonce;
    qInfo("CatalogUpdateChannel: catalog update requested, nonce %s", qPrintable(nonce));
    emit requested();
}

} // namespace launchy
