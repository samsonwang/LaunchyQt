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

#include "Tasky.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#include <psapi.h>
#include <shlobj.h>
#include <tchar.h>
#include <WinUser.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

// DWMWA_CLOAKED arrived with the Windows 8 SDK, an older SDK misses the
// constant (the attribute query itself is Vista+ and answers E_INVALIDARG,
// so the filter below degrades to a no-op on Windows 7).
#ifndef DWMWA_CLOAKED
#define DWMWA_CLOAKED 14
#endif

// HICON conversion lives in a different module on each major version: Qt 5 keeps
// it in QtWinExtras (QtWin::fromHICON), Qt 6 dropped that module and provides
// QImage::fromHICON() in QtGui instead. Only the Qt 5 branch needs the extra
// include (and the extra link, see the Plugin.Tasky target in src/CMakeLists.txt).
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#include <QtWin>
#endif

#endif

#include <algorithm>

#include <QtGui>
#include <QCryptographicHash>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QPixmap>

#include "PluginInterface/Runtime.h"
#include "PluginInterface/PluginMsg.h"

#include "TaskyWidget.h"

#define PLUGIN_NAME "Tasky"

using namespace launchy;

namespace TaskyOption {
const char* const MAX_RESULTS = "Tasky/MaxResults";
const char* const MATCH_PROCESS_NAME = "Tasky/MatchProcessName";
} // namespace TaskyOption

static QList<QString> g_windowTitles;
static QList<QString> g_iconPaths;
// The executable base name behind each window, filled in lockstep with the
// titles above so a result can be matched by its program ("notepad") as well
// as by its title. Empty when the process could not be opened.
static QList<QString> g_windowExeNames;
// The window handles behind the titles above, filled in lockstep by the same
// enumeration: the launch must activate one of the windows the results
// offered, not the first window a fresh lookup happens to find.
static QList<HWND> g_windowHandles;
// The result identity of each window, filled in lockstep with the titles as
// well. It is what a CatItem carries in its fullPath, so a launch can pick the
// window the chosen row was built from instead of the first window that happens
// to carry the same title (see windowItemKey()).
static QList<QString> g_windowKeys;
static HWND g_hSelectedWindow = NULL;

// The image path of every process touched by the current enumeration, keyed by
// its process id. Opening a process is the expensive part of building the
// results - an OpenProcess plus a module read per window, on every keystroke -
// and one process usually owns several windows, so the answer is cached here.
// It lives exactly one query: a pid is recycled by the system and must not
// outlive the enumeration that saw it.
static QHash<DWORD, QString> g_exePaths;

// The executable behind a window, the stable identity its icon is cached
// under. Returns an empty string when the process cannot be opened (an elevated
// process, for instance); the callers then fall back to the window class.
static QString exePathOfWindow(HWND hWnd, QHash<DWORD, QString>* cache) {
    DWORD procId = 0;
    GetWindowThreadProcessId(hWnd, &procId);

    if (procId == 0 || !cache)
        return QString();

    // A failed open is cached as well: without that, every further window of
    // the same process would retry the same failing OpenProcess.
    QHash<DWORD, QString>::const_iterator cached = cache->constFind(procId);
    if (cached != cache->constEnd()) {
        return cached.value();
    }

    QString path;
    HANDLE hndl = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, false, procId);
    if (hndl != 0) {
        WCHAR filename[2048];
        if (GetModuleFileNameExW(hndl, NULL, filename, sizeof(filename) / sizeof(WCHAR))) {
            path = QString::fromWCharArray(filename);
        }
        CloseHandle(hndl);
    }
    cache->insert(procId, path);
    return path;
}

// The returned icon is owned by the caller: it is extracted, not shared, and
// must be freed with DestroyIcon() once it is no longer needed. The path is the
// one the enumeration already resolved, so this never opens the process again.
static HICON getHIconFromExe(const QString& exePath) {
    if (exePath.isEmpty()) {
        return NULL;
    }
    HICON hIcon = NULL;
    ExtractIconExW((const wchar_t*)exePath.utf16(), 0, &hIcon, 0, 1);
    return hIcon;
}

static BOOL windowHasTaskbarButton(HWND hWnd) {
    if (!hWnd)
        return FALSE; // Not a window

    if (!::IsWindowVisible(hWnd))
        return FALSE; // Not visible

    // UWP and other modern applications keep several top-level windows per
    // instance, all but the shown one sit "cloaked" behind the DWM: visible
    // by every Win32 flag below, yet never on screen. Without this check
    // they fill the results with entries no switch could ever show.
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(hWnd, DWMWA_CLOAKED,
                                        &cloaked, sizeof(cloaked)))
        && cloaked != 0) {
        return FALSE; // Cloaked, off screen
    }

    LONG style = GetWindowLong(hWnd, GWL_STYLE);
    LONG exStyle = GetWindowLong(hWnd, GWL_EXSTYLE);

    if (style & WS_CHILD)
        return FALSE;

    if (exStyle & WS_EX_TOOLWINDOW)
        return FALSE;

    return TRUE;
}

// A window whose thread stopped responding would block the whole enumeration
// on its message queue forever: every message below is bounded by a short
// timeout, and Windows aborts the wait at once when the target thread is
// officially hung (SMTO_ABORTIFHUNG), so a dead application freezes the
// keystroke handling of launchy no longer than this. SMTO_BLOCK keeps the
// wait from dispatching messages on this thread, the enumeration stays
// re-entrancy free like a plain SendMessage would be.
static const UINT kTitleMsgFlags = SMTO_ABORTIFHUNG | SMTO_BLOCK;
static const UINT kTitleMsgTimeoutMs = 200;

// The title of a window, bounded by the timeout above. Returns false when
// the window has no title, or did not answer in time.
static bool windowTitleOf(HWND hWnd, QString* title) {
    DWORD_PTR len = 0;
    if (!::SendMessageTimeoutW(hWnd, WM_GETTEXTLENGTH, 0, 0,
                               kTitleMsgFlags, kTitleMsgTimeoutMs, &len)) {
        return false;
    }
    if (len == 0) {
        return false; // No Title
    }

    QScopedArrayPointer<wchar_t> buffer(new wchar_t[len + 1]);
    DWORD_PTR copied = 0;
    if (!::SendMessageTimeoutW(hWnd, WM_GETTEXT, len + 1,
                               reinterpret_cast<LPARAM>(buffer.data()),
                               kTitleMsgFlags, kTitleMsgTimeoutMs, &copied)
        || copied == 0) {
        return false;
    }
    *title = QString::fromWCharArray(buffer.data(), static_cast<int>(copied));
    return true;
}

static BOOL CALLBACK enumWindowsProc(HWND hWnd, LPARAM lParam) {
    Tasky* pPlugin = (Tasky*)lParam;
    if (!pPlugin) {
        return TRUE;
    }

    if (!windowHasTaskbarButton(hWnd)) {
        return TRUE;
    }

    QString title;
    if (!windowTitleOf(hWnd, &title)) {
        return TRUE; // No Title, or the window is hung
    }

    // Resolve the executable path once per window and reuse it for both the
    // match below and the icon cache key. The per-process cache is what keeps
    // this from opening the same process again for each of its windows.
    const QString exePath = exePathOfWindow(hWnd, &g_exePaths);
    const QString exeBaseName =
        exePath.isEmpty() ? QString() : QFileInfo(exePath).completeBaseName();

    g_windowTitles.push_back(title);
    g_windowExeNames.push_back(exeBaseName);
    g_iconPaths.push_back(pPlugin->getIconFromHWND(hWnd, exePath));
    g_windowHandles.push_back(hWnd);

    return TRUE;
}

// The identity a result row carries in its fullPath. A title is not an identity:
// two windows can be called "Untitled - Notepad" and are still two windows, so
// with the title alone the rows collapse into one item and Enter can only ever
// reach the first of them. The 1-based rank among the windows sharing that
// title, in Z-order, tells them apart.
//
// The rank is appended only when a title is really duplicated, and then for
// every member of the group, so the keys still sort in Z-order among themselves
// - the absolute tiebreaker in rankBefore is a plain fullPath string compare.
// A unique title keeps the historic "title.Tasky" key, and with it the usage and
// promotion history the user already accumulated. The rank is zero padded
// because of that same string compare: "#10" would otherwise sort before "#2".
static QString windowItemKey(const QString& title, int rank, bool duplicated) {
    if (!duplicated) {
        return title + "." + PLUGIN_NAME;
    }
    return QString("%1#%2.").arg(title).arg(rank, 2, 10, QChar('0'))
           + PLUGIN_NAME;
}

// An ordered, case-insensitive subsequence match replaces the old character
// count test: "abc" no longer matches a title that merely holds the same
// letters in any order, every search character must be found after the
// previous one. The returned score ranks the matches, lower is better, and
// is meant to become the usage the final catalog sort orders by:
//   -1          no match
//   0..size-1   the title contains the search text, score is its position
//   >= size     scattered subsequence, score is size + span (last - first)
// so a contiguous match always outranks a scattered one at equal length.
static int matchWindowTitle(const QString& search, const QString& windowTitle) {
    if (search.isEmpty()) {
        return 0; // no filter: every window matches, at the same rank
    }

    const int noMatch = -1;
    const int at = windowTitle.indexOf(search, 0, Qt::CaseInsensitive);
    if (at >= 0) {
        return at; // contiguous match, the earlier the position the better
    }

    int first = -1;
    int last = -1;
    for (int i = 0; i < search.size(); ++i) {
        const int found = windowTitle.indexOf(search[i], last + 1, Qt::CaseInsensitive);
        if (found < 0) {
            return noMatch;
        }
        if (first < 0) {
            first = found;
        }
        last = found;
    }
    return windowTitle.size() + (last - first);
}

// Score a window against the query. The title is always considered; the
// executable's base name ("notepad") is considered too when the option is on,
// so a window can be reached by its program even when the title carries no
// useful text. The better (lower) of the two scores wins; -1 is "no match".
static int matchWindow(const QString& search, const QString& windowTitle,
                       const QString& exeBaseName, bool matchProcessName) {
    int score = matchWindowTitle(search, windowTitle);
    if (matchProcessName && !exeBaseName.isEmpty()) {
        const int exeScore = matchWindowTitle(search, exeBaseName);
        if (exeScore >= 0 && (score < 0 || exeScore < score)) {
            score = exeScore;
        }
    }
    return score;
}

void Tasky::getName(QString* name) {
    *name = PLUGIN_NAME;
}

void Tasky::init() {
    initIconCache();
    readSettings();
}

void Tasky::readSettings() {
    m_maxResults = qBound(0, g_settings->value(TaskyOption::MAX_RESULTS, 0).toInt(), 100);
    m_matchProcessName = g_settings->value(TaskyOption::MATCH_PROCESS_NAME, false).toBool();
}

void Tasky::setPath(const QString* path) {
    Q_ASSERT(path);
    m_libPath = *path;
    qDebug() << "Tasky::setPath, m_libPath:" << m_libPath;
}

void Tasky::getLabels(QList<InputData>* inputList) {
    QString text = inputList->first().getText();
    //text.replace(" ", "");
    if (text.compare("tasky", Qt::CaseInsensitive) == 0) {
        inputList->first().setLabel(LABEL_TASKY);
    }
}

void Tasky::getResults(QList<InputData>* inputList, QList<CatItem>* result) {
    if (!inputList
        || inputList->isEmpty()
        || inputList->count() > 3
        || !inputList->first().hasLabel(LABEL_TASKY)) {
        return;
    }

    g_windowTitles.clear();
    g_iconPaths.clear();
    g_windowHandles.clear();
    g_windowExeNames.clear();
    g_windowKeys.clear();
    g_exePaths.clear();
    // The icon cache is resolved once at init and never wiped per query,
    // this only covers a plugin that somehow missed MSG_INIT.
    if (m_iconCacheDir.isEmpty())
        initIconCache();

    EnumWindows(enumWindowsProc, (LPARAM)this);

    // Assign every window its result identity. This runs over the whole
    // enumeration, not only over the windows the query matches, so the keys stay
    // index aligned with the handles above.
    QHash<QString, int> titleCounts;
    for (const QString& title : g_windowTitles) {
        ++titleCounts[title];
    }
    QHash<QString, int> titleRanks;
    g_windowKeys.reserve(g_windowTitles.size());
    for (const QString& title : g_windowTitles) {
        const int rank = ++titleRanks[title];
        g_windowKeys.push_back(
            windowItemKey(title, rank, titleCounts.value(title) > 1));
    }

    QString text = inputList->last().getText();

    QList<CatItem> matches;
    for (int i = 0; i < g_windowTitles.size(); ++i) {
        const int score = matchWindow(text, g_windowTitles[i],
                                      g_windowExeNames[i], m_matchProcessName);
        if (score < 0) {
            continue;
        }

        CatItem item(g_windowKeys[i],
                     g_windowTitles[i],
                     LABEL_TASKY,
                     g_iconPaths[i]);
        // Usage is the only lever a plugin has over the final catalog sort:
        // the tighter the match, the higher the usage. Equal scores share one
        // usage, so their relative order falls through to the Z-order: by the
        // push_back order left to right, and by windowItemKey()'s rank for
        // windows that carry the same title.
        item.usage = 50000 - score;
        matches.push_back(item);
    }

    // The result cap has to pick the best matches, not the first ones: the
    // enumeration above is in Z-order, not match order. A stable sort keeps the
    // Z-order among equal scores.
    if (m_maxResults > 0 && matches.size() > m_maxResults) {
        std::stable_sort(matches.begin(), matches.end(),
                         [](const CatItem& a, const CatItem& b) {
                             return a.usage > b.usage;
                         });
        matches = matches.mid(0, m_maxResults);
    }

    *result += matches;
}

QString Tasky::getIcon() const {
    return m_libPath + "/tasky.png";
}

void Tasky::getCatalog(QList<CatItem>* items) {
    items->push_back(CatItem("Tasky.tasky", "Tasky", LABEL_TASKY, getIcon()));
}

void Tasky::launchItem(QList<InputData>* id, CatItem* item) {
    Q_UNUSED(item)

    CatItem* base = (id->count() == 1) ? &id->first().getTopResult() : &id->last().getTopResult();

    // Activate the very window the chosen row was built from. The row's fullPath
    // is the identity getResults() assigned (the title, plus the Z-order rank
    // when that title is shared), so two windows called alike stay two distinct
    // results and Enter reaches the one that was picked. Looking the row up by
    // title could only ever find the topmost of them.
    g_hSelectedWindow = NULL;
    const int count = qMin(g_windowKeys.size(), g_windowHandles.size());
    for (int i = 0; i < count; ++i) {
        if (g_windowKeys[i] == base->fullPath) {
            g_hSelectedWindow = g_windowHandles[i];
            break;
        }
    }

    // The handle was enumerated when the results were built and may be stale
    // by now: the window was closed, or the handle value was recycled since.
    if (g_hSelectedWindow == NULL || !IsWindow(g_hSelectedWindow)) {
        g_hSelectedWindow = NULL;
        return;
    }

    WINDOWPLACEMENT wp;
    if (!GetWindowPlacement(g_hSelectedWindow, &wp))
        return;

    // A minimized window has to be restored before it can be raised, so that
    // case deliberately continues into the raise below. Q_FALLTHROUGH() records
    // the intent where the compiler looks for it, a comment does not silence
    // -Wimplicit-fallthrough.
    switch (wp.showCmd) {
    case SW_SHOWMINIMIZED:
        ShowWindow(g_hSelectedWindow, SW_RESTORE);
        Q_FALLTHROUGH();
    case SW_SHOWNORMAL:
    case SW_SHOWMAXIMIZED:
    default:
        BringWindowToTop(g_hSelectedWindow);
        break;
    }

    SetForegroundWindow(g_hSelectedWindow);
    SetActiveWindow(g_hSelectedWindow);
    return;
}

void Tasky::doDialog(QWidget* parent, QWidget** dialog) {
    if (m_gui == nullptr) {
        m_gui = new TaskyWidget(parent);
        *dialog = m_gui;
    }
}

void Tasky::endDialog(bool accept) {
    // The widget is owned by its parent (the option dialog's plugin box); the
    // parent deletes it when the page is torn down. Tasky holds only a
    // non-owning pointer, so it must not delete or close the widget here.
    if (accept && m_gui != nullptr) {
        m_gui->writeOptions();
        init();
    }
    m_gui = nullptr;
}

// Resolve the icon cache directory once per Launchy run. The icons are
// throwaway data and the install dir is not writable for a normal user in a
// portable setup, so they live under the app temp path like WebSearchPy keeps
// its favicons: <temp>/Launchy/Tasky.
//
// Nothing is wiped here. The .png files are the cache itself, they are reused
// across queries and Launchy restarts; only .tmp leftovers of a save that was
// interrupted are removed, they are never useful.
void Tasky::initIconCache() {
    m_iconCacheDir = launchy::getAppTempPath(false) + "/Tasky";
    QDir iconDir(m_iconCacheDir);
    if (!iconDir.exists()) {
        iconDir.mkpath(".");
    }
    QDirIterator iconDirIt(iconDir);
    while (iconDirIt.hasNext()) {
        const QString filePath = iconDirIt.next();
        if (filePath.endsWith(".tmp", Qt::CaseInsensitive)) {
            QFile::remove(filePath);
        }
    }
}

// The cache file of a window, keyed by the identity of whatever the icon comes
// from: the process image, or - when the process cannot be opened - its window
// class. The window handle is never part of the key. It is recycled by the
// system, so a name built from it used to resurface on an unrelated window and
// hand it a stranger's icon.
//
// A basename is no identity either: "setup.exe", "app.exe" and friends are
// installed in many places with different icons, so the whole path is what gets
// hashed. The result is opaque on purpose, the file holds throwaway data and is
// looked up by key, never by reading the name.
QString Tasky::iconCachePath(const QString& exePath, const QString& className) const {
    if (m_iconCacheDir.isEmpty())
        return QString();

    QString source;
    if (!exePath.isEmpty()) {
        source = "exe:" + exePath.toLower();
    }
    else if (!className.isEmpty()) {
        // The icon reachable without the process is the class icon, so the class
        // is the closest thing to an identity here. Window class names are
        // registered per process, so two programs can share a name (every
        // Chromium shell is "Chrome_WidgetWin_1"): a mis-keyed icon stays
        // possible, but it is far rarer than the handle recycling this replaces,
        // and the set of names stays small instead of growing with every window
        // that ever existed.
        source = "class:" + className.toLower();
    }
    else {
        return QString();
    }

    const QByteArray digest =
        QCryptographicHash::hash(source.toUtf8(), QCryptographicHash::Sha1);
    return m_iconCacheDir + "/" + QString::fromLatin1(digest.toHex().left(16)) + ".png";
}

// The cache only holds png files, and a window query that arrives mid-save
// must never see a half written one: write to a temp name first, then rename.
static void saveIconPng(const QPixmap& pix, const QString& path) {
    QString tmpPath = path + ".tmp";
    QFile::remove(tmpPath);
    if (!pix.save(tmpPath, "PNG")) {
        QFile::remove(tmpPath);
        return;
    }
    QFile::remove(path);
    QFile::rename(tmpPath, path);
}

// HICON to pixmap, per major version: Qt 5 has no such conversion in QtGui and
// routes it through QtWinExtras, Qt 6 removed QtWinExtras and answers it with
// QImage::fromHICON() (Qt 6.0 and later). Keeping the difference in one helper
// means the extraction code below reads the same on both branches.
static QPixmap pixmapFromHIcon(HICON hIcon) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    return QtWin::fromHICON(hIcon);
#else
    return QPixmap::fromImage(QImage::fromHICON(hIcon));
#endif
}

QString Tasky::getIconFromHWND(HWND hWnd, const QString& exePath) {
    // A window whose process cannot be opened still has an icon to offer: the
    // one its class carries. That is also what the cache has to be keyed on
    // then, see iconCachePath().
    QString className;
    if (exePath.isEmpty()) {
        WCHAR cls[256];
        if (GetClassNameW(hWnd, cls, sizeof(cls) / sizeof(WCHAR))) {
            className = QString::fromWCharArray(cls);
        }
    }

    QString iconPath = iconCachePath(exePath, className);
    if (iconPath.isEmpty())
        return iconPath;

    // no need to extract anything while the cached icon exists
    if (QFile::exists(iconPath)) {
        return iconPath;
    }

    // try to get large icon from window
    //
    // A class icon is shared by the system, DestroyIcon() must never touch it;
    // an icon extracted from an exe is owned by this process and leaks unless
    // it is freed once the pixmap conversion is done, hence ownedIcon below.
    HICON hIcon = (HICON)GetClassLongPtr(hWnd, GCLP_HICON);
    bool ownedIcon = false;

    // if not possible, get large icon from exe
    if (hIcon == NULL) {
        hIcon = getHIconFromExe(exePath);
        ownedIcon = (hIcon != NULL);
    }

    if (hIcon != NULL) {
        QPixmap qpix = pixmapFromHIcon(hIcon);

        if (qpix.width() < 32) {
            if (ownedIcon) {
                DestroyIcon(hIcon);
            }
            hIcon = getHIconFromExe(exePath);
            ownedIcon = (hIcon != NULL);

            if (hIcon != NULL) {
                qpix = pixmapFromHIcon(hIcon);
            }
        }
        if (ownedIcon) {
            DestroyIcon(hIcon);
        }
        saveIconPng(qpix, iconPath);
    }

    return iconPath;
}

Tasky::Tasky()
    : m_gui(nullptr),
      m_maxResults(0),
      m_matchProcessName(false),
      LABEL_TASKY(PLUGIN_NAME) {
}

Tasky::~Tasky() {
}

int Tasky::msg(int msgId, void* wParam, void* lParam) {
    bool handled = false;
    switch (msgId) {
    case MSG_INIT:
        init();
        handled = true;
        break;

    case MSG_GET_LABELS:
        getLabels((QList<InputData>*) wParam);
        handled = true;
        break;

    case MSG_GET_NAME:
        getName((QString*)wParam);
        handled = true;
        break;

    case MSG_GET_RESULTS:
        getResults((QList<InputData>*) wParam, (QList<CatItem>*) lParam);
        handled = true;
        break;

    case MSG_GET_CATALOG:
        getCatalog((QList<CatItem>*) wParam);
        handled = true;
        break;

    case MSG_LAUNCH_ITEM:
        launchItem((QList<InputData>*) wParam, (CatItem*)lParam);
        handled = true;
        break;

    case MSG_DO_DIALOG:
        doDialog((QWidget*)wParam, (QWidget**)lParam);
        break;

    case MSG_END_DIALOG:
        endDialog((bool)wParam);
        break;

    case MSG_SET_PATH:
        setPath((const QString*)wParam);
        break;

    default:
        break;
    }

    return handled;
}
