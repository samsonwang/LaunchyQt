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

#include "Verby.h"

#include <stdlib.h>

#include <QtGlobal>
#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tchar.h>
#include <winreg.h>
#endif

#include <QDebug>
#include <QFileInfo>
#include <QDir>
#include <QClipboard>

#include "PluginInterface/PluginMsg.h"
#include "PluginInterface/PluginLabels.h"

#include "VerbyWidget.h"

using namespace launchy;

namespace VerbyOption {
const char* const DIR_PROPERTIES = "Verby/DirectoryProperties/Enabled";
const char* const RUN_AS_ADMIN = "Verby/RunAsAdmin/Enabled";
const char* const OPEN_CONTAINING_FOLDER = "Verby/OpenContainingFolder/Enabled";
const char* const OPEN_SHORTCUT_FOLDER = "Verby/OpenShortcutFolder/Enabled";
const char* const COPY_PATH = "Verby/CopyPathToClipboard/Enabled";
const char* const FILE_PROPERTIES = "Verby/FileProperties/Enabled";
} // namespace VerbyOption

// Owners that identify Launchy's own file and directory items: the indexed
// catalog never sets a plugin name at all, and the browse-as-you-type results
// from FileSearch carry NAME_LAUNCHY.
static bool isLaunchyOwnedItem(const QString& owner) {
    return owner.isEmpty()
        || owner == NAME_LAUNCHY;
}

#ifdef Q_OS_WIN
// Open a folder with the shell's DEFAULT verb (lpVerb = NULL), not with the
// literal "open" verb. A file manager that replaces Explorer normally leaves
// Directory\shell\open alone: it registers a verb of its own (xplorer2's
// open_x2, ...) and makes that the default verb of the progid, which is what
// the shell picks when no verb is named. On a stock Windows there is no open
// command under Directory at all, so naming it explicitly lands on the built-in
// Explorer handler whatever the default verb says. NULL is also what
// platform().runProgram() passes, so a folder reached through a verb result and
// a folder opened from the catalog are handed to the same handler.
static void shellOpenFolder(const QString& folderPath) {
    SHELLEXECUTEINFOW shellExecInfo = { sizeof(shellExecInfo) };

    shellExecInfo.fMask = SEE_MASK_FLAG_NO_UI;
    shellExecInfo.hwnd = NULL;
    shellExecInfo.lpVerb = NULL;
    shellExecInfo.lpFile = (LPCWSTR)folderPath.utf16();
    shellExecInfo.lpParameters = NULL;
    shellExecInfo.lpDirectory = NULL;
    shellExecInfo.nShow = SW_NORMAL;
    shellExecInfo.hInstApp = NULL;

    // A failure here is silent otherwise: the folder just does not open.
    if (!ShellExecuteExW(&shellExecInfo)) {
        qWarning() << "Verby, failed to open folder:" << folderPath
                   << ", error:" << (quint32)GetLastError();
    }
}

// Return true when the default handler for folders is stock Windows Explorer.
// Third-party file managers (xplorer2, Directory Opus, Files, ...) register
// their own verb and make it the Folder progid's default verb (xplorer2 uses
// open_x2); only Explorer understands the "/select" command line that
// highlights the target, so the select path below is used only for Explorer.
//
// The resolution follows the shell's own rules: read the default verb from
// Folder\shell, then its command from Folder\shell\<verb>\command, and check
// the executable name.
static bool defaultFolderHandlerIsExplorer() {
    static const wchar_t* const kExplorerExe = L"explorer.exe";

    // 1) Default verb of the Folder progid. On a stock Windows this is "open";
    //    a file manager that replaces Explorer points it at its own verb.
    wchar_t verb[256] = { 0 };
    DWORD verbSize = sizeof(verb);
    QString verbName;
    if (RegGetValueW(HKEY_CLASSES_ROOT, L"Folder\\shell", NULL,
                     RRF_RT_REG_SZ, NULL, verb, &verbSize) == ERROR_SUCCESS
        && verb[0] != L'\0') {
        verbName = QString::fromWCharArray(verb);
    }
    else {
        // No default verb -> fall back to the conventional "open".
        verbName = QStringLiteral("open");
    }

    // The verb value is a plain verb name for folder handlers, but strip a
    // possible MUI "@module,-id" prefix just in case.
    if (verbName.startsWith(QLatin1Char('@'))) {
        const int comma = verbName.indexOf(QLatin1Char(','));
        verbName = comma > 0 ? verbName.mid(comma + 1) : QString();
    }
    if (verbName.isEmpty()) {
        return false;
    }

    // 2) The command for that verb. Check both registry views so a 32-bit
    //    Launchy on 64-bit Windows still sees the native handler.
    const QString subkey = QStringLiteral("Folder\\shell\\%1\\command")
        .arg(verbName);

    for (REGSAM view : { KEY_WOW64_64KEY, KEY_WOW64_32KEY }) {
        wchar_t value[2048] = { 0 };
        DWORD size = sizeof(value);
        LONG result = RegGetValueW(HKEY_CLASSES_ROOT,
                                   (LPCWSTR)subkey.utf16(), NULL,
                                   RRF_RT_REG_SZ, NULL, value, &size);
        if (result != ERROR_SUCCESS || value[0] == L'\0') {
            continue;
        }

        // The command is typically quoted, e.g.
        //   "%SystemRoot%\Explorer.exe" /idlist,...
        // Pull the executable token out of the command line, then compare its
        // filename case-insensitively.
        const QString command = QString::fromWCharArray(value).trimmed();
        QString exeToken = command;
        if (exeToken.startsWith(QLatin1Char('"'))) {
            const int close = exeToken.indexOf(QLatin1Char('"'), 1);
            if (close > 0) {
                exeToken = exeToken.mid(1, close - 1);
            }
        }
        else {
            const int space = exeToken.indexOf(QLatin1Char(' '));
            if (space > 0) {
                exeToken = exeToken.left(space);
            }
        }

        const QString fileName = QFileInfo(exeToken).fileName();
        if (fileName.compare(QString::fromWCharArray(kExplorerExe),
                             Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

// Open the folder and, when the default handler is Explorer, also select
// targetFile. For any third-party file manager there is no portable "select"
// syntax, so the folder is just opened (no selection) instead of passing a
// parameter it would misinterpret as a path.
static void shellOpenFolderAndSelect(const QString& folderPath,
                                     const QString& targetFile) {
    if (!defaultFolderHandlerIsExplorer()) {
        shellOpenFolder(folderPath);
        return;
    }

    // Explorer's (undocumented but stable) "/select" form: it opens the
    // parent and highlights the file. The path is always double-quoted so
    // commas and spaces survive.
    const QString parameter = QStringLiteral("/select,\"%1\"")
        .arg(QDir::toNativeSeparators(targetFile));

    SHELLEXECUTEINFOW shellExecInfo = { sizeof(shellExecInfo) };
    shellExecInfo.fMask = SEE_MASK_FLAG_NO_UI;
    shellExecInfo.hwnd = NULL;
    shellExecInfo.lpVerb = L"open";
    shellExecInfo.lpFile = L"explorer.exe";
    shellExecInfo.lpParameters = (LPCWSTR)parameter.utf16();
    shellExecInfo.lpDirectory = NULL;
    shellExecInfo.nShow = SW_NORMAL;
    shellExecInfo.hInstApp = NULL;

    if (!ShellExecuteExW(&shellExecInfo)) {
        qWarning() << "Verby, failed to open folder and select:" << targetFile
                   << ", error:" << (quint32)GetLastError();
    }
}
#endif

void Verby::init() {
}

void Verby::setPath(const QString* path) {
    m_libPath = *path;
    qDebug() << "Verby::setPath, m_libPath:" << m_libPath;
}

void Verby::getName(QString* str) {
    *str = "Verby";
}

QString Verby::getIcon() {
    return m_libPath + "/verby.png";
}

void Verby::getLabels(QList<launchy::InputData>* inputData) {
    if (inputData->count() != 2) {
        return;
    }

    // Only items from Launchy's own file catalog get verbs, so that an item
    // added by another plugin keeps its owner.
    //
    // Ask the matched item, never the query. A label on the first segment is
    // only valid for the pass that set it (parse() drops every label on the
    // next keystroke), and the order the plugins of one pass are called in is
    // no contract either: the registry walks its table in directory-name order
    // today, and installing or renaming a plugin quietly rearranges that. So
    // "did some plugin claim this segment before me" is nothing to build on.
    // The item's owner is stable for as long as the item stays matched, and it
    // is exactly what launchItem() routes on.
    //
    // Verby counts as an owner because getResults rewrites the item's plugin
    // name for the launch routing, and the first segment's top result is never
    // refreshed again while a second segment exists.
    const QString& owner = inputData->first().getTopResult().pluginName;
    if (!isLaunchyOwnedItem(owner) && owner != m_pluginName) {
        return;
    }

    QString path = inputData->first().getTopResult().fullPath;
    QFileInfo info(path);
    if (info.isSymLink()) {
        inputData->first().setLabel(LABEL_LINK);
    }
    else if (info.isDir()) {
        inputData->first().setLabel(LABEL_DIR);
    }
    else if (info.isExecutable()) {
        inputData->first().setLabel(LABEL_EXEC);
    }
    else if (info.isFile()) {
        inputData->first().setLabel(LABEL_FILE);
    }
}

const QString& Verby::getIconPath() const {
    return m_libPath;
}

bool Verby::isMatch(const QString& text1, const QString& text2) {
    int text2Length = text2.length();
    int curChar = 0;
    foreach(QChar c, text1) {
        if (c.toLower() == text2[curChar].toLower()) {
            ++curChar;
            if (curChar >= text2Length) {
                return true;
            }
        }
    }
    return false;
}

void Verby::addCatItem(QString text, QList<CatItem>* results,
                       QString fullName, QString shortName, QString iconName,
                       const char* enabledKey) {
    if (!launchy::g_settings->value(QString::fromLatin1(enabledKey), true).toBool()) {
        return;
    }
    if (text.isEmpty() || isMatch(shortName, text)) {
        CatItem item(fullName, shortName, m_pluginName, m_libPath + "/" + iconName);
        item.usage = launchy::g_settings->value("Verby/" + shortName.replace(" ", ""), 0).toInt();
        results->push_back(item);
    }
}

void Verby::updateUsage(CatItem& item) {
    QString verb = item.shortName;
    verb.replace(" ", ""); // remove spaces to use as configuration key
    launchy::g_settings->setValue("Verby/" + verb, item.usage + 1);
}

void Verby::getResults(QList<InputData>* inputData, QList<CatItem>* results) {
    if (inputData->count() != 2) {
        return;
    }
    QString text = inputData->at(1).getText();

    if (inputData->first().hasLabel(LABEL_DIR)) {
        addCatItem(text, results, "Properties", "Directory properties", "verby_properties.png", VerbyOption::DIR_PROPERTIES);
    }
    else if (inputData->first().hasLabel(LABEL_EXEC)) {
        addCatItem(text, results, "Run as", "Run as admin", "verby_run.png", VerbyOption::RUN_AS_ADMIN);
        addCatItem(text, results, "Open containing folder", "Open containing folder", "verby_opencontainer.png", VerbyOption::OPEN_CONTAINING_FOLDER);
        addCatItem(text, results, "Copy path", "Copy path to clipboard", "verby_copy.png", VerbyOption::COPY_PATH);
        addCatItem(text, results, "Properties", "File properties", "verby_properties.png", VerbyOption::FILE_PROPERTIES);
    }
    else if (inputData->first().hasLabel(LABEL_FILE)) {
        addCatItem(text, results, "Open containing folder", "Open containing folder", "verby_opencontainer.png", VerbyOption::OPEN_CONTAINING_FOLDER);
        addCatItem(text, results, "Copy path", "Copy path to clipboard", "verby_copy.png", VerbyOption::COPY_PATH);
        addCatItem(text, results, "Properties", "File properties", "verby_properties.png", VerbyOption::FILE_PROPERTIES);
    }
    else if (inputData->first().hasLabel(LABEL_LINK)) {
        addCatItem(text, results, "Run as", "Run as admin", "verby_run.png", VerbyOption::RUN_AS_ADMIN);
        addCatItem(text, results, "Open containing folder", "Open containing folder", "verby_opencontainer.png", VerbyOption::OPEN_CONTAINING_FOLDER);
        addCatItem(text, results, "Open shortcut folder", "Open shortcut folder", "verby_opencontainer.png", VerbyOption::OPEN_SHORTCUT_FOLDER);
        addCatItem(text, results, "Copy path", "Copy path to clipboard", "verby_copy.png", VerbyOption::COPY_PATH);
        addCatItem(text, results, "Properties", "File properties", "verby_properties.png", VerbyOption::FILE_PROPERTIES);
    }
    else {
        return;
    }

    // Claim the item so that Launchy hands the launch to Verby instead of running
    // the file itself: LaunchyWidget::launchItem() picks the plugin from the top
    // result of the first segment, so that is the only place the owner of the
    // query has to be written.
    inputData->first().getTopResult().pluginName = m_pluginName;

    // ensure there's always an item at the top of the list for launching with parameters.
    results->push_front(CatItem("Run " + inputData->first().getText(),
                                inputData->last().getText(),
                                m_pluginName,
                                m_libPath + "/verby_run.png"));
}

int Verby::launchItem(QList<InputData>* inputData, CatItem* item) {
    Q_UNUSED(item)

    if (inputData->count() != 2) {
        // Tell Launchy to handle the command
        return MSG_CONTROL_LAUNCHITEM;
    }

    QString noun = inputData->first().getTopResult().fullPath;
    CatItem& verbItem = inputData->last().getTopResult();
    QString verb = verbItem.shortName;

    qDebug() << "verby::launchItem:" << noun << verb;
    if (verb == "Run as admin") {
#ifdef Q_OS_WIN
        SHELLEXECUTEINFOW shellExecInfo = { sizeof(shellExecInfo) };

        shellExecInfo.fMask = SEE_MASK_FLAG_NO_UI;
        shellExecInfo.hwnd = NULL;
        shellExecInfo.lpVerb = L"runas";
        shellExecInfo.lpFile = (LPCWSTR)noun.utf16();
        shellExecInfo.lpParameters = NULL;
        QDir dir(noun);
        QFileInfo info(noun);
        if (!info.isDir() && info.isFile()) {
            dir.cdUp();
        }
        QString filePath = QDir::toNativeSeparators(dir.absolutePath());
        shellExecInfo.lpDirectory = (LPCWSTR)filePath.utf16();
        shellExecInfo.nShow = SW_NORMAL;
        shellExecInfo.hInstApp = NULL;

        ShellExecuteExW(&shellExecInfo);
#endif
    }
    else if (verb == "Open containing folder") {
        QFileInfo info(noun);
        if (info.isSymLink()) {
            info.setFile(info.symLinkTarget());
        }

#ifdef Q_OS_WIN
        shellOpenFolderAndSelect(QDir::toNativeSeparators(info.absolutePath()),
                                 info.canonicalFilePath());
#endif
    }
    else if (verb == "Open shortcut folder") {
        QFileInfo info(noun);

#ifdef Q_OS_WIN
        shellOpenFolder(QDir::toNativeSeparators(info.absolutePath()));
#endif
    }
    else if (verb == "Copy path to clipboard") {
        QFileInfo info(noun);
        if (info.isSymLink()) {
            info.setFile(info.symLinkTarget());
        }
        QClipboard* clipboard = QApplication::clipboard();
        clipboard->setText(QDir::toNativeSeparators(info.canonicalFilePath()));
    }
    else if (verb == "File properties") {
#ifdef Q_OS_WIN
        SHELLEXECUTEINFOW shellExecInfo = { sizeof(shellExecInfo) };

        shellExecInfo.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_INVOKEIDLIST;
        shellExecInfo.hwnd = NULL;
        shellExecInfo.lpVerb = L"properties";
        QString filePath = QDir::toNativeSeparators(noun);
        shellExecInfo.lpFile = (LPCWSTR)filePath.utf16();
        shellExecInfo.lpIDList = NULL;
        shellExecInfo.lpParameters = NULL;
        shellExecInfo.lpDirectory = NULL;
        shellExecInfo.nShow = SW_NORMAL;
        shellExecInfo.hInstApp = NULL;

        ShellExecuteExW(&shellExecInfo);
#endif
    }
    else {
        // Tell Launchy to handle the command
        qDebug() << "verby::launchItem, launchy should handle the item";
        return MSG_CONTROL_LAUNCHITEM;
    }

    updateUsage(verbItem);
    return true;
}

void Verby::doDialog(QWidget* parent, QWidget** newDlg) {
    if (m_gui == nullptr) {
        qDebug() << "Verby::doDialog, create gui";
        m_gui = new VerbyWidget(parent);
        *newDlg = m_gui;
    }
}

void Verby::endDialog(bool accept) {
    // The widget is owned by its parent (the option dialog's plugin box); the
    // parent deletes it when the page is torn down. Verby holds only a
    // non-owning pointer, so it must not delete or close the widget here.
    if (accept && m_gui != nullptr) {
        m_gui->writeOptions();
        init();
    }
    m_gui = nullptr;
}

Verby::Verby()
    : m_gui(nullptr),
      m_pluginName("Verby"),
      LABEL_DIR("verby_directory"),
      LABEL_FILE("verby_file"),
      LABEL_LINK("verby_link"),
      LABEL_EXEC("verby_exec") {
}

Verby::~Verby() {
}

int Verby::msg(int msgId, void* wParam, void* lParam) {
    int handled = 0;
    switch (msgId) {
    case MSG_INIT:
        init();
        handled = true;
        break;
    case MSG_GET_NAME:
        getName((QString*)wParam);
        handled = true;
        break;
    case MSG_GET_LABELS:
        getLabels((QList<InputData>*) wParam);
        handled = true;
        break;
    case MSG_GET_RESULTS:
        getResults((QList<InputData>*) wParam, (QList<CatItem>*) lParam);
        handled = true;
        break;
    case MSG_LAUNCH_ITEM:
        handled = launchItem((QList<InputData>*) wParam, (CatItem*)lParam);
        break;
    case MSG_DO_DIALOG:
        doDialog((QWidget*)wParam, (QWidget**)lParam);
        break;
    case MSG_END_DIALOG:
        endDialog(wParam != 0);
        break;
    case MSG_SET_PATH:
        setPath((QString*)wParam);
        break;

    default:
        break;
    }

    return handled;
}
