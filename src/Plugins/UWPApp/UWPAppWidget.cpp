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

#include "UWPAppWidget.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "PluginInterface/Runtime.h"

using namespace launchy;

Gui::Gui(QWidget* parent)
    : QWidget(parent),
      m_rescan(nullptr) {
    setWindowTitle(tr("UWPApp"));

    QVBoxLayout* layout = new QVBoxLayout(this);

    QLabel* info = new QLabel(
        tr("This plugin indexes Windows Store (UWP) applications and adds them "
           "to the catalog, so they can be launched by name."),
        this);
    info->setWordWrap(true);
    layout->addWidget(info);

    m_rescan = new QPushButton(tr("Rescan applications"), this);
    m_rescan->setToolTip(tr("Rebuilds the catalog so newly installed or removed "
                            "applications are picked up. The scan runs after "
                            "this dialog is closed."));
    connect(m_rescan, &QPushButton::clicked, this, &Gui::rescan);
    layout->addWidget(m_rescan);

    layout->addStretch(1);
}

Gui::~Gui() {
}

void Gui::rescan() {
    // Request a catalog rebuild; the options dialog performs it once accepted.
    ++g_needRebuildCatalog;
}

void Gui::writeOptions() {
    // No persistent options to write yet.
}
