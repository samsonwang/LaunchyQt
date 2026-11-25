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

#include "CatalogUpdateCommand.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>

#include "PluginInterface/Runtime.h"

#include "Core/SettingsManager.h"
#include "Core/StartupOption.h"

#include "Platform/Platform.h"

#include "CatalogLock.h"
#include "CatalogUpdateChannel.h"

namespace launchy {
namespace {

// The GUI's own log directory (getAppTempPath(), i.e. %TEMP%/Launchy), a
// different file: launchy.log is opened with "w" by the GUI, so a second writer
// would truncate the run in progress. Appending is safe because nothing else
// writes this one.
const char* const CATALOG_UPDATE_LOG_NAME = "catalog-update.log";

// One line per run, appended. Failures to log are ignored on purpose: there is
// no other channel to report them through (the executable has no console), and
// losing the log must not turn a successful delivery into a failed run.
void appendLog(const QString& profile, const QString& message) {
    QFile file(getAppTempPath() + "/" + QString::fromLatin1(CATALOG_UPDATE_LOG_NAME));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        return;
    }

    // The log directory is per user, not per profile, so one scheduled task per
    // profile appends into the same file: every line has to say which task wrote
    // it.
    const QString line = QStringLiteral("%1 [%2] %3\n")
                             .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz")))
                             .arg(profile.isEmpty() ? QStringLiteral("default") : profile)
                             .arg(message);
    file.write(line.toUtf8());
}

// Somebody owns the configuration directory: hand the rebuild over by dropping
// the request where the running GUI will see it. No waiting, no answer -- see
// the header.
int postUpdateRequest(const QString& configDirectory, const QString& profile) {
    const QString nonce = CatalogUpdateChannel::newNonce();
    if (!CatalogUpdateChannel::post(configDirectory, nonce)) {
        // The path comes from the channel itself: this line has to name the file
        // the write actually failed on, not a second spelling of it.
        appendLog(profile, QStringLiteral("error, could not write %1")
                               .arg(CatalogUpdateChannel::requestFilePath(configDirectory)));
        return 1;
    }

    appendLog(profile, QStringLiteral("posted nonce=%1").arg(nonce));
    return 0;
}

} // namespace

int runCatalogUpdateCommand(int argc, char* argv[], const StartupOption& option) {
    // Qt Core only. applicationDirPath() -- which the platform uses to locate a
    // portable configuration directory -- lives in QCoreApplication, and nothing
    // below ever needs a window system.
    QCoreApplication application(argc, argv);

    // Same order as main(): the platform has to answer where the configuration
    // lives before the settings can be loaded from there.
    initPlatform();
    SettingsManager::instance().load(platform().directories(),
                                     platform().defaultCatalogDirectories());

    const QString configDirectory = SettingsManager::instance().configDirectory();
    const QString profile = option.profile;

    int exitCode = 0;
    if (configDirectory.isEmpty()) {
        appendLog(profile, QStringLiteral("error, config directory is empty"));
        exitCode = 1;
    }
    else {
        const CatalogLock::State state = CatalogLock::probe(configDirectory);
        switch (state) {
        case CatalogLock::State::Held:
            exitCode = postUpdateRequest(configDirectory, profile);
            break;
        case CatalogLock::State::Free:
            // No GUI for this configuration directory: nothing to pre-warm, and
            // leaving a request behind would only replay at the next startup.
            // Not a failure -- a scheduled task firing while the launcher is
            // closed is the normal case.
            appendLog(profile, QStringLiteral("skipped, no live instance owns %1")
                                   .arg(CatalogLock::lockFilePath(configDirectory)));
            break;
        case CatalogLock::State::Error:
            appendLog(profile, QStringLiteral("error, cannot use the lock file in %1")
                                   .arg(configDirectory));
            exitCode = 1;
            break;
        }
    }

    // Same teardown order as main(): the platform goes before the settings that
    // may still consult it. There is no widget and no application object to
    // release -- the QCoreApplication above is a stack object.
    cleanupPlatform();
    g_settings.clear();

    return exitCode;
}

} // namespace launchy
