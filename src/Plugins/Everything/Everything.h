/*
Everything: Plugin for LaunchyQt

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

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

#include "PluginInterface/CatalogItem.h"
#include "PluginInterface/InputData.h"
#include "PluginInterface/PluginInterface.h"

#include "EverythingApi.h"
#include "EverythingQuery.h"

class EverythingWidget;

namespace launchy {

// QSettings keys of this plugin. Declared here so the options page (gui.cpp)
// and the reader (Everything.cpp) cannot drift apart; defined in Everything.cpp.
namespace EverythingOption {
extern const char* const MAX_RESULTS;
extern const char* const MIN_QUERY_LENGTH;
extern const char* const SORT_MODE;
extern const char* const MATCH_PATH;
extern const char* const INCLUDE_FOLDERS;
extern const char* const QUERY_AFTER_TAB;
extern const char* const USAGE;
extern const char* const DLL_PATH;
extern const char* const EXE_PATH;
extern const char* const AUTO_START;
} // namespace EverythingOption

// Adds Everything's file search to the per-keystroke results.
//
// Everything is an optional host: the SDK DLL is not part of the Everything
// client, and the client may not be running. Both are ordinary states here --
// the plugin is loaded either way and simply contributes nothing, which is why
// it lives in a plugin instead of in LaunchyCore (Core is Qt Core only and
// headless; this is a Windows-only index owned by another process).
class Everything : public QObject, public PluginInterface {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID PLUGININTERFACE_IID)
    Q_INTERFACES(launchy::PluginInterface)

public:
    Everything();
    ~Everything() override;

    int msg(int msgId, void* wParam = nullptr, void* lParam = nullptr) override;

private:
    void getName(QString* name);
    void init();

    void getResults(QList<InputData>* inputData, QList<CatItem>* results);
    void launchItem(QList<InputData>* inputData, CatItem* item);
    void doDialog(QWidget* parent, QWidget** dialog);
    void endDialog(bool accept);

    void readSettings();
    QString dllStatusText();
    QString runStatusText();
    QString cacheKey(const QString& text) const;
    bool queryHits(const QString& text, QList<EverythingHit>* hits);

    // Starts the Everything client if the plugin is about to query and the
    // client is not answering IPC. A no-op when auto-start is off or no
    // everything.exe is found, so the auto-start is silent unless the user
    // configured or auto-detected a client. The cooldown keeps the
    // running-probe from firing on every keystroke.
    void ensureEverythingRunning();

    EverythingApi m_api;
    EverythingSettings m_settings;
    QString m_pluginName;
    EverythingWidget* m_gui;

    // Resolved path of everything.exe (empty when none is configured or found).
    QString m_exePath;
    // Whether the plugin may start the client on its own (see AUTO_START).
    bool m_autoStart;
    QElapsedTimer m_autoStartCooldown;

    // Three slow queries in a row and the plugin stops asking for this session,
    // instead of freezing the window on every keystroke while Everything
    // rebuilds its index.
    int m_slowQueries;

    // Everything is re-queried on every keystroke, and typing then deleting a
    // character asks the same question twice; a small cache makes that free.
    QHash<QString, QList<EverythingHit>> m_cache;
    QList<QString> m_cacheOrder;
};

} // namespace launchy
