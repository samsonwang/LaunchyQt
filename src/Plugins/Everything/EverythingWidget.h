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

#include <QString>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;

// Options page of the Everything plugin.
//
// Two things live here that the query itself does not need: the path of
// Everything64.dll (automatic discovery covers installed and portable copies,
// this is the escape hatch) and a status line, because "Everything is not
// running" and "the SDK is missing" look identical from the result list -- both
// are simply no results.
class EverythingWidget : public QWidget {
    Q_OBJECT

public:
    explicit EverythingWidget(const QString& statusText, QWidget* parent = nullptr);
    ~EverythingWidget() override;

    // Writes the page back to g_settings. The plugin re-reads them in init().
    void writeOptions();

private slots:
    void browseDll();
    void browseExe();

private:
    QLabel* m_status;
    QSpinBox* m_maxResults;
    QSpinBox* m_minQueryLength;
    QComboBox* m_sort;
    QSpinBox* m_usage;
    QCheckBox* m_matchPath;
    QCheckBox* m_includeFolders;
    QCheckBox* m_queryAfterTab;
    QLineEdit* m_dllPath;
    QLineEdit* m_exePath;
    QCheckBox* m_autoStart;
};
