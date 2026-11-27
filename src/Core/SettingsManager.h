/*
Launchy: Application Launcher
Copyright (C) 2010  Josh Karlin, Simon Capewell

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/

#pragma once

#include <QList>
#include <QMap>
#include <QString>

#include <functional>

#include "Directory.h"

namespace launchy {

class SettingsManager {
public:
    static SettingsManager& instance();

public:
    // Read the ini file behind the given directory roots and default catalog
    // list. The caller supplies both, so the same code runs against the real
    // platform and against a temporary profile in the tests -- which is why
    // this file knows nothing about the platform library.
    //
    // The defaults are written as they are given. A platform that can spell a
    // profile location as a variable delivers them that way already (see
    // PlatformBase::defaultCatalogDirectories), so a brand new profile starts
    // out with "%APPDATA%\..." instead of the account name. An ini that already
    // exists is never rewritten: its names are stored exactly as they are, here
    // and in writeCatalogDirectories.
    void load(const QMap<QString, QList<QString>>& roots,
              const QList<Directory>& defaultCatalogDirectories);

    bool isPortable() const;

    // Convert between portable and installed mode. Returns false when the
    // files could not be moved; reporting that is the caller's job, because
    // core has no way to show a message box. On failure the mode is left
    // unchanged -- flipping it while the files are still in the old directory
    // would make the app read a profile that does not exist.
    bool setPortable(bool makePortable);

    // Directory that holds the settings files, it follows the current mode
    // (portable or installed) and the active profile
    QString configDirectory() const;

    QList<QString> directory(const QString& name) const;
    QString catalogFilename() const;
    QString historyFilename() const;
    QString skinPath(const QString& skinName) const;
    void removeAll();

    void setProfileName(const QString& name);

    QList<Directory> readCatalogDirectories();
    void writeCatalogDirectories(QList<Directory>& directories);

    // Fix up catalog directories that point into another user's profile, add
    // the built-in ones and move them to the front. The list is only modified
    // in memory, returns true when 'directories' was modified.
    //
    // 'expand' resolves %VAR% references the way the catalog builder does
    // (PlatformBase::expandEnvironmentVars), so a configured "%APPDATA%\..."
    // entry matches its own built-in counterpart whatever the platform spells
    // it like: without it the merge re-adds the other spelling and the folder is
    // indexed -- and listed -- twice. The expansion is only used for comparing.
    // Empty means "compare literally", which is all a platform without
    // environment expansion can do.
    //
    // This is the ONE place that may replace a stored name: the user asked to
    // restore the defaults, so an entry that names a built-in folder but spells
    // it with the absolute path of this account takes over the built-in
    // spelling ("%APPDATA%\..."). An entry that already uses a variable keeps it.
    // Loading settings and saving them store names exactly as they are.
    bool mergeDefaultCatalogDirectories(
        QList<Directory>& directories,
        const std::function<QString(const QString&)>& expand = {});

private:
    SettingsManager();
    Q_DISABLE_COPY(SettingsManager)

private:
    QString configDirectory(bool portable) const;

private:
    bool m_portable;
    QString m_profileName;
    QMap<QString, QList<QString>> m_roots;
    QList<Directory> m_defaultDirs;
};
} // namespace launchy
