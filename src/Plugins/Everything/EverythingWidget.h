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

#include "ui_EverythingWidget.h"

#include <QString>
#include <QWidget>

// Options page of the Everything plugin.
//
// Two things live here that the query itself does not need: the path of
// Everything64.dll (automatic discovery covers installed and portable copies,
// this is the escape hatch) and a status line, because "Everything is not
// running" and "the SDK is missing" look identical from the result list -- both
// are simply no results.
class EverythingWidget : public QWidget, private Ui::EverythingWidget {
    Q_OBJECT

public:
    explicit EverythingWidget(const QString& dllPath, const QString& exePath,
                              const QString& runStatus, bool sdkLoaded, QWidget* parent = nullptr);
    ~EverythingWidget() override;

    // Writes the page back to g_settings. The plugin re-reads them in init().
    void writeOptions();

private slots:
    void browseDll();
    void browseExe();

private:
    // Configured paths (g_settings DLL_PATH / EXE_PATH). The labels show the
    // resolved paths; these hold what Browse picked so writeOptions can store it.
    QString m_dllPathValue;
    QString m_exePathValue;
};
