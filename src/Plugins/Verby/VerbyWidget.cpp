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

#include "VerbyWidget.h"

#include "PluginInterface/Runtime.h"

#include "Verby.h"

using namespace launchy;

VerbyWidget::VerbyWidget(QWidget* parent)
    : QWidget(parent) {
    setupUi(this);
    readOptions();
}

VerbyWidget::~VerbyWidget() {
    this->hide();
}

void VerbyWidget::readOptions() {
    checkRunAsAdmin->setChecked(
        g_settings->value(VerbyOption::RUN_AS_ADMIN, true).toBool());
    checkOpenContainingFolder->setChecked(
        g_settings->value(VerbyOption::OPEN_CONTAINING_FOLDER, true).toBool());
    checkOpenShortcutFolder->setChecked(
        g_settings->value(VerbyOption::OPEN_SHORTCUT_FOLDER, true).toBool());
    checkCopyPath->setChecked(
        g_settings->value(VerbyOption::COPY_PATH, true).toBool());
    checkFileProperties->setChecked(
        g_settings->value(VerbyOption::FILE_PROPERTIES, true).toBool());
    checkDirectoryProperties->setChecked(
        g_settings->value(VerbyOption::DIR_PROPERTIES, true).toBool());
}

void VerbyWidget::writeOptions() {
    g_settings->setValue(VerbyOption::RUN_AS_ADMIN, checkRunAsAdmin->isChecked());
    g_settings->setValue(VerbyOption::OPEN_CONTAINING_FOLDER, checkOpenContainingFolder->isChecked());
    g_settings->setValue(VerbyOption::OPEN_SHORTCUT_FOLDER, checkOpenShortcutFolder->isChecked());
    g_settings->setValue(VerbyOption::COPY_PATH, checkCopyPath->isChecked());
    g_settings->setValue(VerbyOption::FILE_PROPERTIES, checkFileProperties->isChecked());
    g_settings->setValue(VerbyOption::DIR_PROPERTIES, checkDirectoryProperties->isChecked());
}
