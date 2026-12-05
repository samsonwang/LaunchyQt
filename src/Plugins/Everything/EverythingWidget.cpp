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

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "PluginInterface/Runtime.h"

#include "Everything.h"

using namespace launchy;

EverythingWidget::EverythingWidget(const QString& statusText, QWidget* parent)
    : QWidget(parent),
      m_status(nullptr),
      m_maxResults(nullptr),
      m_minQueryLength(nullptr),
      m_sort(nullptr),
      m_usage(nullptr),
      m_matchPath(nullptr),
      m_includeFolders(nullptr),
      m_queryAfterTab(nullptr),
      m_dllPath(nullptr),
      m_exePath(nullptr),
      m_autoStart(nullptr) {
    setWindowTitle(tr("Everything"));

    QVBoxLayout* layout = new QVBoxLayout(this);

    // Why there are no results, if there are none. Selectable so a path can be
    // copied out of it.
    m_status = new QLabel(statusText, this);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_status);

    QFormLayout* form = new QFormLayout();

    m_maxResults = new QSpinBox(this);
    m_maxResults->setRange(0, 100);
    m_maxResults->setValue(g_settings->value(EverythingOption::MAX_RESULTS, 10).toInt());
    m_maxResults->setToolTip(tr("How many file results this plugin adds at most. "
                                "0 turns the plugin off without unloading it."));
    form->addRow(tr("Maximum results:"), m_maxResults);

    m_minQueryLength = new QSpinBox(this);
    m_minQueryLength->setRange(1, 20);
    m_minQueryLength->setValue(g_settings->value(EverythingOption::MIN_QUERY_LENGTH, 2).toInt());
    m_minQueryLength->setToolTip(tr("Shorter queries are not sent to Everything: one letter "
                                    "matches half the disk."));
    form->addRow(tr("Minimum query length:"), m_minQueryLength);

    m_sort = new QComboBox(this);
    m_sort->addItem(tr("Name"));
    m_sort->addItem(tr("Date modified (newest first)"));
    m_sort->addItem(tr("Run count (most used first)"));
    m_sort->setCurrentIndex(
        qBound(0, g_settings->value(EverythingOption::SORT_MODE, 0).toInt(), 2));
    m_sort->setToolTip(tr("The order Everything itself returns the hits in. Launchy then ranks "
                          "the merged list, so this only decides between equally good matches."));
    form->addRow(tr("Everything sort order:"), m_sort);

    m_usage = new QSpinBox(this);
    m_usage->setRange(0, 50000);
    m_usage->setSingleStep(100);
    m_usage->setValue(qBound(0, g_settings->value(EverythingOption::USAGE, 0).toInt(), 50000));
    m_usage->setToolTip(tr("0 keeps file results interleaved with the catalog by match quality. "
                           "A high value makes them win the usage tie-break, which is the only way "
                           "a plugin result can be pushed above catalog items."));
    form->addRow(tr("Result weight:"), m_usage);

    m_matchPath = new QCheckBox(tr("Match the path, not just the file name"), this);
    m_matchPath->setChecked(g_settings->value(EverythingOption::MATCH_PATH, false).toBool());
    form->addRow(m_matchPath);

    m_includeFolders = new QCheckBox(tr("Include folders"), this);
    m_includeFolders->setChecked(g_settings->value(EverythingOption::INCLUDE_FOLDERS, true).toBool());
    form->addRow(m_includeFolders);

    m_queryAfterTab = new QCheckBox(tr("Search after Tab as well"), this);
    m_queryAfterTab->setChecked(g_settings->value(EverythingOption::QUERY_AFTER_TAB, false).toBool());
    m_queryAfterTab->setToolTip(tr("Off by default: after a Tab the last segment is an argument "
                                   "for the command picked in the first one."));
    form->addRow(m_queryAfterTab);

    layout->addLayout(form);

    QHBoxLayout* dllRow = new QHBoxLayout();
    QLabel* dllLabel = new QLabel(tr("Everything64.dll:"), this);
    m_dllPath = new QLineEdit(g_settings->value(EverythingOption::DLL_PATH).toString(), this);
    m_dllPath->setPlaceholderText(tr("auto-detect"));
    m_dllPath->setToolTip(tr("Empty means: search the plugin folder, Launchy's folder, "
                             "Everything's own folder and the registry."));
    QPushButton* browse = new QPushButton(tr("Browse..."), this);
    connect(browse, &QPushButton::clicked, this, &EverythingWidget::browseDll);
    dllRow->addWidget(dllLabel);
    dllRow->addWidget(m_dllPath, 1);
    dllRow->addWidget(browse);
    layout->addLayout(dllRow);

    m_autoStart = new QCheckBox(tr("Start Everything automatically when needed"), this);
    m_autoStart->setChecked(g_settings->value(EverythingOption::AUTO_START, false).toBool());
    m_autoStart->setToolTip(tr("Launch everything.exe in the background when the plugin is "
                               "about to query and the client is not running."));
    layout->addWidget(m_autoStart);

    QHBoxLayout* exeRow = new QHBoxLayout();
    QLabel* exeLabel = new QLabel(tr("everything.exe:"), this);
    m_exePath = new QLineEdit(g_settings->value(EverythingOption::EXE_PATH).toString(), this);
    m_exePath->setPlaceholderText(tr("auto-detect"));
    m_exePath->setToolTip(tr("The Everything client is started in the background when the "
                             "plugin needs it. Empty means: find it on PATH or in "
                             "Everything's own folder."));
    QPushButton* browseExe = new QPushButton(tr("Browse..."), this);
    connect(browseExe, &QPushButton::clicked, this, &EverythingWidget::browseExe);
    exeRow->addWidget(exeLabel);
    exeRow->addWidget(m_exePath, 1);
    exeRow->addWidget(browseExe);
    layout->addLayout(exeRow);

    QLabel* hint = new QLabel(
        tr("Everything64.dll ships with the Everything SDK (voidtools.com/Everything-SDK.zip), "
           "not with the Everything client."),
        this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    layout->addStretch(1);
}

EverythingWidget::~EverythingWidget() {
}

void EverythingWidget::browseDll() {
    const QString current = m_dllPath->text().trimmed();
    const QString startDir = current.isEmpty()
        ? QDir::homePath()
        : QFileInfo(current).absolutePath();

    const QString file = QFileDialog::getOpenFileName(
        this, tr("Select Everything64.dll"), startDir,
        tr("Everything SDK (Everything64.dll);;All files (*.*)"));
    if (!file.isEmpty()) {
        m_dllPath->setText(QDir::toNativeSeparators(file));
    }
}

void EverythingWidget::browseExe() {
    const QString current = m_exePath->text().trimmed();
    const QString startDir = current.isEmpty()
        ? QDir::homePath()
        : QFileInfo(current).absolutePath();

    const QString file = QFileDialog::getOpenFileName(
        this, tr("Select everything.exe"), startDir,
        tr("Everything (everything.exe);;All files (*.*)"));
    if (!file.isEmpty()) {
        m_exePath->setText(QDir::toNativeSeparators(file));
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
    g_settings->setValue(EverythingOption::DLL_PATH, m_dllPath->text().trimmed());
    g_settings->setValue(EverythingOption::EXE_PATH, m_exePath->text().trimmed());
    g_settings->setValue(EverythingOption::AUTO_START, m_autoStart->isChecked());
}
