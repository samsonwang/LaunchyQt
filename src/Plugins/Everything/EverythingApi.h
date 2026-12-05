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

#include <QLibrary>
#include <QString>
#include <QVector>

#include "EverythingQuery.h"

#if defined(_WIN32)
#define LAUNCHY_EVERYTHING_STDCALL __stdcall
#else
#define LAUNCHY_EVERYTHING_STDCALL
#endif

namespace launchy {

// Run-time wrapper around the Everything SDK DLL (Everything64.dll).
//
// The DLL ships with the SDK, not with the Everything client, and the client may
// not be running, so nothing here may be linked at build time: a missing DLL is
// an ordinary state (the plugin simply contributes no results), not a load
// failure of Launchy or of this plugin.
//
// The wrapper also keeps <windows.h> out of this plugin: the SDK's exports are
// re-declared below with the plain C types behind LPCWSTR / BOOL / DWORD, which
// is all the header needs and keeps the Qt headers un-polluted by min/max and
// friends.
class EverythingApi {
public:
    EverythingApi();
    ~EverythingApi();

    // Loads the first candidate that exists and resolves. An explicit path (a
    // file, or the folder that holds the DLL) wins; see candidatePaths() for the
    // automatic order.
    bool load(const QString& configuredPath);

    // Unloads the DLL and forgets the resolved exports. Nothing is shared with
    // the Everything client but IPC, so unloading is safe; the plugin only does
    // it when its options are applied.
    void unload();

    bool isLoaded() const;
    QString dllPath() const;
    QString version() const;

    // Runs one query and fills hits. On failure returns false and leaves a
    // human readable reason in errorText (cleared on success).
    bool query(const QString& text, const EverythingSettings& settings,
               QList<EverythingHit>* hits, QString* errorText);

    // Whether Everything answers IPC at all. Implemented as one real query with
    // a hard limit of one result: it is the only check that covers every failure
    // mode (client not running, UIPI block, Lite build without IPC).
    bool isEverythingRunning(QString* errorText);

    // Records the launch in Everything's own run history, which is what the
    // "run count" sort mode reads back on the next query.
    void incRunCount(const QString& fullPath);

    // Error code -> short description, for the options page and the log.
    static QString errorCodeText(unsigned long code);

    // Resolves the path of everything.exe (the client, not the SDK DLL): an
    // explicit file path wins, then PATH, then Everything's own install folder.
    // Empty when nothing is found. Used by the auto-start in the plugin.
    static QString findEverythingExe(const QString& configuredPath);

private:
    // Everything SDK exports as the DLL really declares them.
    typedef void (LAUNCHY_EVERYTHING_STDCALL* SetSearchWFn)(const wchar_t*);
    typedef void (LAUNCHY_EVERYTHING_STDCALL* SetBoolFn)(int);
    typedef void (LAUNCHY_EVERYTHING_STDCALL* SetDwordFn)(unsigned long);
    typedef int (LAUNCHY_EVERYTHING_STDCALL* QueryWFn)(int);
    typedef unsigned long (LAUNCHY_EVERYTHING_STDCALL* GetNumResultsFn)();
    typedef const wchar_t* (LAUNCHY_EVERYTHING_STDCALL* GetResultFileNameWFn)(unsigned long);
    typedef unsigned long (LAUNCHY_EVERYTHING_STDCALL* GetResultFullPathNameWFn)(
        unsigned long, wchar_t*, unsigned long);
    typedef int (LAUNCHY_EVERYTHING_STDCALL* IsFolderResultFn)(unsigned long);
    typedef unsigned long (LAUNCHY_EVERYTHING_STDCALL* GetLastErrorFn)();
    typedef unsigned long (LAUNCHY_EVERYTHING_STDCALL* IncRunCountFn)(const wchar_t*);
    typedef unsigned long (LAUNCHY_EVERYTHING_STDCALL* GetVersionFn)();

    bool resolveSymbols();
    void resetPointers();

    static QStringList candidatePaths(const QString& configuredPath);
    static unsigned long sortConstant(int sortMode);

    QLibrary m_lib;
    QString m_dllPath;
    QString m_version;

    SetSearchWFn m_setSearchW;
    SetBoolFn m_setMatchPath;
    SetBoolFn m_setMatchCase;
    SetBoolFn m_setMatchWholeWord;
    SetBoolFn m_setRegex;
    SetDwordFn m_setMax;
    SetDwordFn m_setOffset;
    SetDwordFn m_setSort;
    SetDwordFn m_setRequestFlags;
    QueryWFn m_queryW;
    GetNumResultsFn m_getNumResults;
    GetResultFileNameWFn m_getResultFileNameW;
    GetResultFullPathNameWFn m_getResultFullPathNameW;
    IsFolderResultFn m_isFolderResult;
    GetLastErrorFn m_getLastError;
    IncRunCountFn m_incRunCountFromFileNameW;
    GetVersionFn m_getMajorVersion;
    GetVersionFn m_getMinorVersion;
    GetVersionFn m_getRevision;

    // One path buffer for the whole query loop; the SDK writes the full path
    // into it and Windows paths can be longer than MAX_PATH.
    QVector<wchar_t> m_pathBuffer;
};

} // namespace launchy
