/*
Verby: Plugin for Launchy
Copyright (C) 2009  Simon Capewell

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

#include "PluginInterface/PluginInterface.h"
#include "PluginInterface/CatalogItem.h"
#include "PluginInterface/InputData.h"

class VerbyWidget;

// QSettings keys for the per-verb enable flags. Declared here so the options
// page (gui.cpp) and the result builder (Verby.cpp) cannot drift apart; the
// values are defined in Verby.cpp. Each verb also keeps a usage counter under
// its parent key ("Verby/<verb>", an int); the enable flag is the boolean
// "<verb>/enabled" next to it.
namespace VerbyOption {
extern const char* const DIR_PROPERTIES;
extern const char* const RUN_AS_ADMIN;
extern const char* const OPEN_CONTAINING_FOLDER;
extern const char* const OPEN_SHORTCUT_FOLDER;
extern const char* const COPY_PATH;
extern const char* const FILE_PROPERTIES;
} // namespace VerbyOption

class Verby : public QObject, public launchy::PluginInterface {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID PLUGININTERFACE_IID)
    Q_INTERFACES(launchy::PluginInterface)
public:
    Verby();
    virtual ~Verby();

    virtual int msg(int msgId, void* wParam, void* lParam);

private:
    void getName(QString* name);
    void init();
    void setPath(const QString* path);
    void getLabels(QList<launchy::InputData>* inputData);
    void getResults(QList<launchy::InputData>* inputData, QList<launchy::CatItem>* results);
    int launchItem(QList<launchy::InputData>* inputData, launchy::CatItem* item);
    void doDialog(QWidget* parent, QWidget** dialog);
    void endDialog(bool accept);
    bool isMatch(const QString& text1, const QString& text2);
    void addCatItem(QString text, QList<launchy::CatItem>* results, QString fullName, QString shortName, QString iconName, const char* enabledKey);
    void updateUsage(launchy::CatItem& item);
    QString getIcon();
    const QString& getIconPath() const;

    //void getCatalog(QList<CatItem>* items);
private:
    QString m_pluginName;
    QString m_libPath;
    VerbyWidget* m_gui;

    const QString LABEL_FILE;
    const QString LABEL_DIR;
    const QString LABEL_LINK;
    const QString LABEL_EXEC;
};

