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

#include "EverythingWidget.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QPushButton>

#include "PluginInterface/Runtime.h"

#include "Everything.h"

using namespace launchy;

EverythingWidget::EverythingWidget(const QString& dllPath, const QString& exePath,
                                    const QString& runStatus, bool sdkLoaded, QWidget* parent)
    : QWidget(parent),
      m_dllPathValue(g_settings->value(EverythingOption::DLL_PATH).toString()),
      m_exePathValue(g_settings->value(EverythingOption::EXE_PATH).toString()) {
    setupUi(this);

    // Keep the option dialog's background instead of the viewport's own
    // (darker) fill. The viewport is created by QScrollArea itself, so it has no
    // .ui entry; ID selectors scope the transparency to the containers only, so
    // the controls inside keep their own backgrounds.
    scrollArea->viewport()->setObjectName(QStringLiteral("everythingScrollViewport"));
    scrollArea->viewport()->setStyleSheet(
        QStringLiteral("#everythingScrollViewport { background: transparent; }"));
    scrollContent->setStyleSheet(
        QStringLiteral("#scrollContent { background: transparent; }"));

    m_status->setText(dllPath);
    m_status_2->setText(exePath);

    if (runStatus.isEmpty()) {
        m_runStatus->hide();
    } else {
        m_runStatus->setText(runStatus);
    }

    // Only shown while the SDK is missing: once the DLL is recognized the line
    // above already says where it was found, and the hint would be noise.
    dllHint->setVisible(!sdkLoaded);

    m_autoStart->setChecked(g_settings->value(EverythingOption::AUTO_START, false).toBool());

    m_maxResults->setValue(g_settings->value(EverythingOption::MAX_RESULTS, 10).toInt());
    m_minQueryLength->setValue(g_settings->value(EverythingOption::MIN_QUERY_LENGTH, 2).toInt());
    m_sort->setCurrentIndex(
        qBound(0, g_settings->value(EverythingOption::SORT_MODE, 0).toInt(), 2));
    m_usage->setValue(qBound(0, g_settings->value(EverythingOption::USAGE, 0).toInt(), 50000));
    m_matchPath->setChecked(g_settings->value(EverythingOption::MATCH_PATH, false).toBool());
    m_includeFolders->setChecked(g_settings->value(EverythingOption::INCLUDE_FOLDERS, true).toBool());
    m_queryAfterTab->setChecked(g_settings->value(EverythingOption::QUERY_AFTER_TAB, false).toBool());

    connect(browseDllButton, &QPushButton::clicked, this, &EverythingWidget::browseDll);
    connect(browseExeButton, &QPushButton::clicked, this, &EverythingWidget::browseExe);
}

EverythingWidget::~EverythingWidget() {
}

void EverythingWidget::browseDll() {
    const QString current = m_dllPathValue.trimmed();
    const QString startDir = current.isEmpty()
        ? QDir::homePath()
        : QFileInfo(current).absolutePath();

    const QString file = QFileDialog::getOpenFileName(
        this, tr("Select Everything64.dll"), startDir,
        tr("Everything SDK (Everything64.dll);;All files (*.*)"));
    if (!file.isEmpty()) {
        m_dllPathValue = file;
        m_status->setText(QDir::toNativeSeparators(file));
    }
}

void EverythingWidget::browseExe() {
    const QString current = m_exePathValue.trimmed();
    const QString startDir = current.isEmpty()
        ? QDir::homePath()
        : QFileInfo(current).absolutePath();

    const QString file = QFileDialog::getOpenFileName(
        this, tr("Select everything.exe"), startDir,
        tr("Everything (everything.exe);;All files (*.*)"));
    if (!file.isEmpty()) {
        m_exePathValue = file;
        m_status_2->setText(QDir::toNativeSeparators(file));
    }
}

void EverythingWidget::writeOptions() {
    g_settings->setValue(EverythingOption::MAX_RESULTS, m_maxResults->value());
    g_settings->setValue(EverythingOption::MIN_QUERY_LENGTH, m_minQueryLength->value());
    g_settings->setValue(EverythingOption::SORT_MODE, m_sort->currentIndex());
    g_settings->setValue(EverythingOption::USAGE, m_usage->value());
    g_settings->setValue(EverythingOption::MATCH_PATH, m_matchPath->isChecked());
    g_settings->setValue(EverythingOption::INCLUDE_FOLDERS, m_includeFolders->isChecked());
    g_settings->setValue(EverythingOption::QUERY_AFTER_TAB, m_queryAfterTab->isChecked());
    g_settings->setValue(EverythingOption::DLL_PATH, m_dllPathValue.trimmed());
    g_settings->setValue(EverythingOption::EXE_PATH, m_exePathValue.trimmed());
    g_settings->setValue(EverythingOption::AUTO_START, m_autoStart->isChecked());
}
