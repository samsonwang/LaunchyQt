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

#include "TaskyWidget.h"

#include "PluginInterface/Runtime.h"

#include "Tasky.h"

using namespace launchy;

TaskyWidget::TaskyWidget(QWidget* parent)
    : QWidget(parent) {
    setupUi(this);
    readOptions();
}

TaskyWidget::~TaskyWidget() {
    this->hide();
}

void TaskyWidget::readOptions() {
    spinMaxResults->setValue(
        g_settings->value(TaskyOption::MAX_RESULTS, 0).toInt());
    checkMatchProcessName->setChecked(
        g_settings->value(TaskyOption::MATCH_PROCESS_NAME, false).toBool());
}

void TaskyWidget::writeOptions() {
    g_settings->setValue(TaskyOption::MAX_RESULTS, spinMaxResults->value());
    g_settings->setValue(TaskyOption::MATCH_PROCESS_NAME, checkMatchProcessName->isChecked());
}
