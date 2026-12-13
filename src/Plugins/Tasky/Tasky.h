/*
Tasky
Copyright (C) 2010  Daniel Ossipoff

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

#include <windows.h>

#include <QList>

#include "PluginInterface/PluginInterface.h"
#include "PluginInterface/InputData.h"
#include "PluginInterface/CatalogItem.h"

class TaskyWidget;

// QSettings keys for this plugin's options. Declared here so the options page
// (TaskyWidget.cpp) and the result builder (Tasky.cpp) cannot drift apart; the
// values are defined in Tasky.cpp.
namespace TaskyOption {
extern const char* const MAX_RESULTS;
extern const char* const MATCH_PROCESS_NAME;
} // namespace TaskyOption

class Tasky : public QObject, public launchy::PluginInterface {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID PLUGININTERFACE_IID)
    Q_INTERFACES(launchy::PluginInterface)
public:
    Tasky();
    virtual ~Tasky();

    virtual int msg(int msgId, void* wParam, void* lParam);

    QString getIconFromHWND(HWND hWnd, const QString& exePath);

private:
    void getName(QString* name);
    void init();
    void readSettings();
    void setPath(const QString* path);
    void getLabels(QList<launchy::InputData>* inputList);
    void getResults(QList<launchy::InputData>* inputList, QList<launchy::CatItem>* result);
    void getCatalog(QList<launchy::CatItem>* item);
    void launchItem(QList<launchy::InputData>* inputList, launchy::CatItem* item);
    void doDialog(QWidget* parent, QWidget** dialog);
    void endDialog(bool accept);
    QString getIcon() const;

    void initIconCache();
    QString iconCachePath(const QString& exePath, const QString& className) const;

private:
    QString m_libPath;
    QString m_iconCacheDir;
    TaskyWidget* m_gui;
    int m_maxResults;
    bool m_matchProcessName;

    const QString LABEL_TASKY;
};

