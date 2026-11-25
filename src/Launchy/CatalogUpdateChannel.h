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

#include <QObject>
#include <QString>

class QFileSystemWatcher;

namespace launchy {

// The one-way request channel between `launchy --update-catalog` and the GUI,
// carried by `catalog.update` in the configuration directory: the command writes
// a nonce, the GUI watches the directory and asks for one rebuild per new nonce.
//
// There is no acknowledgement in either direction. The command's contract ends
// when the nonce is on disk -- it never waits, and it never learns whether a
// rebuild happened. That is what keeps it a short-lived Qt Core process with no
// catalog, no plugins and no event loop; see docs/CATALOG_UPDATE_COMMAND.md.
class CatalogUpdateChannel : public QObject {
    Q_OBJECT
public:
    // The GUI side. Whatever request is already on disk is adopted as the
    // baseline, so a note left behind by an earlier session (nobody was running
    // when the scheduled task fired) is not replayed: this startup is already
    // the freshest state there is. Then the directory is watched.
    explicit CatalogUpdateChannel(const QString& configDirectory, QObject* parent = nullptr);
    ~CatalogUpdateChannel();

    // The command line side: write `nonce` into the request file atomically.
    // Static because that process serves no event loop and needs no watcher.
    static bool post(const QString& configDirectory, const QString& nonce);

    // Where the request of a configuration directory lives -- the ONE place that
    // spells the file name, shared by post(), the watcher and the command's log.
    static QString requestFilePath(const QString& configDirectory);

    // Timestamp plus PID: unique across processes and across reboots, and
    // readable by a human looking into the configuration directory. Only
    // inequality matters here -- nothing anywhere assumes an order.
    static QString newNonce();

signals:
    // A nonce other than the baseline appeared. Always emitted from the event
    // loop, never during construction.
    void requested();

private:
    void onConfigDirectoryChanged();

    QFileSystemWatcher* m_watcher;
    QString m_configDirectory;
    // The nonce currently accounted for: the one read at construction, or the
    // last one reported through requested().
    QString m_handledNonce;
};

} // namespace launchy
