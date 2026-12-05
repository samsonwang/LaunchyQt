/*
Launchy: Application Launcher
Copyright (C) 2007  Josh Karlin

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

#include <QWidget>

class QPushButton;

// Options page of the UWPApp plugin.
//
// UWPApp indexes the shell:AppsFolder verbatim, so there is no per-query knob to
// tune. The page explains what the plugin does and offers a way to re-scan the
// list after applications are installed or removed, which is the one operation
// the plugin itself needs beyond the global catalog rescan.
class Gui : public QWidget {
    Q_OBJECT

public:
    explicit Gui(QWidget* parent = nullptr);
    ~Gui() override;

    // No persistent options yet; kept for the doDialog/endDialog contract.
    void writeOptions();

private slots:
    void rescan();

private:
    QPushButton* m_rescan;
};
