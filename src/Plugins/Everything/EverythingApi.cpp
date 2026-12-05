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

#include "EverythingApi.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>

namespace launchy {

namespace {

// Everything SDK constants (from the SDK's Everything.h). Only the handful this
// plugin uses, so the SDK header -- and with it <windows.h> -- stays out of the
// build.
const unsigned long REQUEST_FILE_NAME_AND_PATH = 0x00000001 | 0x00000002;
const unsigned long SORT_NAME_ASCENDING = 1;
const unsigned long SORT_DATE_MODIFIED_DESCENDING = 14;
const unsigned long SORT_RUN_COUNT_DESCENDING = 20;

// Paths are written into this buffer by the SDK; Windows paths can exceed
// MAX_PATH and Everything happily reports them.
const int PATH_BUFFER_SIZE = 32768;

// The DLL lives inside the SDK package, which users usually unpack next to
// Everything.exe, and the official layout puts it one or two folders down.
QStringList dllNamesInFolder(const QString& folder) {
    QStringList candidates;
    const QString base = QDir::cleanPath(QDir::fromNativeSeparators(folder));
    candidates << base + QLatin1String("/Everything64.dll")
               << base + QLatin1String("/dll/Everything64.dll")
               << base + QLatin1String("/SDK/dll/Everything64.dll")
               << base + QLatin1String("/SDK/Everything64.dll")
               << base + QLatin1String("/x64/Everything64.dll");
    return candidates;
}

// The install folder recorded by an installer build; a portable copy records
// nothing, which is why the drive scan below exists.
void appendRegistryFolder(QStringList* folders) {
    const QStringList keys = {
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\voidtools\\Everything"),
        QStringLiteral("HKEY_CURRENT_USER\\SOFTWARE\\voidtools\\Everything"),
    };
    for (const QString& key : keys) {
        QSettings registry(key, QSettings::NativeFormat);
        const QStringList names = { QStringLiteral("installpath"),
                                    QStringLiteral("InstallLocation"),
                                    QStringLiteral("exe path") };
        for (const QString& name : names) {
            QString value = registry.value(name).toString();
            if (value.isEmpty()) {
                continue;
            }
            QFileInfo info(value);
            folders->append(info.isDir() ? info.absoluteFilePath() : info.absolutePath());
        }
    }
}

// Every folder that can hold Everything's install: the program-files locations
// on every drive, plus the install path recorded by an installer build. A
// portable copy records nothing, which is why the drive scan exists.
QStringList everythingInstallFolders() {
    QStringList folders;

    const QByteArray envNames[] = { QByteArray("ProgramFiles"),
                                    QByteArray("ProgramFiles(x86)"),
                                    QByteArray("ProgramW6432") };
    for (const QByteArray& name : envNames) {
        const QString value = QString::fromLocal8Bit(qgetenv(name.constData()));
        if (!value.isEmpty()) {
            folders << value + QLatin1String("/Everything");
        }
    }
    for (const QFileInfo& drive : QDir::drives()) {
        const QString root = drive.absoluteFilePath();
        folders << root + QLatin1String("/Program Files/Everything")
                << root + QLatin1String("/Program Files (x86)/Everything");
    }
    appendRegistryFolder(&folders);

    const QString everythingExe = QStandardPaths::findExecutable(QStringLiteral("everything.exe"));
    if (!everythingExe.isEmpty()) {
        folders << QFileInfo(everythingExe).absolutePath();
    }

    return folders;
}

} // namespace

EverythingApi::EverythingApi()
    : m_setSearchW(nullptr),
      m_setMatchPath(nullptr),
      m_setMatchCase(nullptr),
      m_setMatchWholeWord(nullptr),
      m_setRegex(nullptr),
      m_setMax(nullptr),
      m_setOffset(nullptr),
      m_setSort(nullptr),
      m_setRequestFlags(nullptr),
      m_queryW(nullptr),
      m_getNumResults(nullptr),
      m_getResultFileNameW(nullptr),
      m_getResultFullPathNameW(nullptr),
      m_isFolderResult(nullptr),
      m_getLastError(nullptr),
      m_incRunCountFromFileNameW(nullptr),
      m_getMajorVersion(nullptr),
      m_getMinorVersion(nullptr),
      m_getRevision(nullptr) {
    m_pathBuffer.resize(PATH_BUFFER_SIZE);
}

EverythingApi::~EverythingApi() {
    unload();
}

bool EverythingApi::isLoaded() const {
    return m_lib.isLoaded();
}

QString EverythingApi::dllPath() const {
    return m_dllPath;
}

QString EverythingApi::version() const {
    return m_version;
}

void EverythingApi::resetPointers() {
    m_setSearchW = nullptr;
    m_setMatchPath = nullptr;
    m_setMatchCase = nullptr;
    m_setMatchWholeWord = nullptr;
    m_setRegex = nullptr;
    m_setMax = nullptr;
    m_setOffset = nullptr;
    m_setSort = nullptr;
    m_setRequestFlags = nullptr;
    m_queryW = nullptr;
    m_getNumResults = nullptr;
    m_getResultFileNameW = nullptr;
    m_getResultFullPathNameW = nullptr;
    m_isFolderResult = nullptr;
    m_getLastError = nullptr;
    m_incRunCountFromFileNameW = nullptr;
    m_getMajorVersion = nullptr;
    m_getMinorVersion = nullptr;
    m_getRevision = nullptr;
}

void EverythingApi::unload() {
    if (m_lib.isLoaded()) {
        m_lib.unload();
    }
    resetPointers();
    m_dllPath.clear();
    m_version.clear();
}

bool EverythingApi::resolveSymbols() {
    resetPointers();

    m_setSearchW = reinterpret_cast<SetSearchWFn>(m_lib.resolve("Everything_SetSearchW"));
    m_setMatchPath = reinterpret_cast<SetBoolFn>(m_lib.resolve("Everything_SetMatchPath"));
    m_setMatchCase = reinterpret_cast<SetBoolFn>(m_lib.resolve("Everything_SetMatchCase"));
    m_setMatchWholeWord = reinterpret_cast<SetBoolFn>(m_lib.resolve("Everything_SetMatchWholeWord"));
    m_setRegex = reinterpret_cast<SetBoolFn>(m_lib.resolve("Everything_SetRegex"));
    m_setMax = reinterpret_cast<SetDwordFn>(m_lib.resolve("Everything_SetMax"));
    m_setOffset = reinterpret_cast<SetDwordFn>(m_lib.resolve("Everything_SetOffset"));
    m_setSort = reinterpret_cast<SetDwordFn>(m_lib.resolve("Everything_SetSort"));
    m_setRequestFlags = reinterpret_cast<SetDwordFn>(m_lib.resolve("Everything_SetRequestFlags"));
    m_queryW = reinterpret_cast<QueryWFn>(m_lib.resolve("Everything_QueryW"));
    m_getNumResults = reinterpret_cast<GetNumResultsFn>(m_lib.resolve("Everything_GetNumResults"));
    m_getResultFileNameW = reinterpret_cast<GetResultFileNameWFn>(
        m_lib.resolve("Everything_GetResultFileNameW"));
    m_getResultFullPathNameW = reinterpret_cast<GetResultFullPathNameWFn>(
        m_lib.resolve("Everything_GetResultFullPathNameW"));
    m_isFolderResult = reinterpret_cast<IsFolderResultFn>(m_lib.resolve("Everything_IsFolderResult"));
    m_getLastError = reinterpret_cast<GetLastErrorFn>(m_lib.resolve("Everything_GetLastError"));

    // Added in Everything 1.4.1 (the SDK is 1.4+, the client may be older). Every
    // use of these is guarded, so their absence only costs a feature.
    m_incRunCountFromFileNameW = reinterpret_cast<IncRunCountFn>(
        m_lib.resolve("Everything_IncRunCountFromFileNameW"));
    m_getMajorVersion = reinterpret_cast<GetVersionFn>(m_lib.resolve("Everything_GetMajorVersion"));
    m_getMinorVersion = reinterpret_cast<GetVersionFn>(m_lib.resolve("Everything_GetMinorVersion"));
    m_getRevision = reinterpret_cast<GetVersionFn>(m_lib.resolve("Everything_GetRevision"));

    // The query loop above cannot run without these: an SDK build missing any of
    // them is not the SDK this plugin knows.
    return m_setSearchW != nullptr && m_queryW != nullptr && m_getNumResults != nullptr
        && m_getResultFileNameW != nullptr && m_getResultFullPathNameW != nullptr
        && m_isFolderResult != nullptr && m_getLastError != nullptr && m_setMax != nullptr
        && m_setMatchPath != nullptr && m_setMatchCase != nullptr && m_setRegex != nullptr
        && m_setOffset != nullptr;
}

QStringList EverythingApi::candidatePaths(const QString& configuredPath) {
    QStringList files;

    const QString configured = configuredPath.trimmed();
    if (!configured.isEmpty()) {
        const QFileInfo info(configured);
        if (info.isFile()) {
            files << info.absoluteFilePath();
        }
        else if (info.isDir()) {
            files << dllNamesInFolder(info.absoluteFilePath());
        }
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    files << dllNamesInFolder(appDir + QLatin1String("/plugins/Everything"));
    files << dllNamesInFolder(appDir);

    // Everything's own folder: the SDK is normally unpacked next to the client,
    // and a portable copy leaves no registry trace to follow.
    const QStringList folders = everythingInstallFolders();
    for (const QString& folder : folders) {
        files << dllNamesInFolder(folder);
    }

    // Deduplicate while keeping the order: the first entry that exists wins.
    QStringList unique;
    QSet<QString> seen;
    for (const QString& file : files) {
        const QString key = QDir::cleanPath(QDir::fromNativeSeparators(file)).toLower();
        if (key.isEmpty() || seen.contains(key)) {
            continue;
        }
        seen.insert(key);
        unique << file;
    }
    return unique;
}

QString EverythingApi::findEverythingExe(const QString& configuredPath) {
    const QString configured = configuredPath.trimmed();
    if (!configured.isEmpty()) {
        const QFileInfo info(configured);
        if (info.isFile()) {
            return QDir::cleanPath(QDir::fromNativeSeparators(info.absoluteFilePath()));
        }
    }

    // On PATH: a portable copy run from the command line is often here.
    const QString fromPath = QStandardPaths::findExecutable(QStringLiteral("everything.exe"));
    if (!fromPath.isEmpty()) {
        return QDir::cleanPath(QDir::fromNativeSeparators(fromPath));
    }

    // Everything's own install folder, program files and the installer's
    // recorded path.
    const QStringList folders = everythingInstallFolders();
    for (const QString& folder : folders) {
        const QString candidate = QDir::cleanPath(QDir::fromNativeSeparators(
            folder + QLatin1String("/everything.exe")));
        if (QFileInfo(candidate).isFile()) {
            return candidate;
        }
    }

    return QString();
}

bool EverythingApi::load(const QString& configuredPath) {
    unload();

    const QStringList candidates = candidatePaths(configuredPath);
    for (const QString& candidate : candidates) {
        if (!QFileInfo(candidate).isFile()) {
            continue;
        }

        m_lib.setFileName(candidate);
        if (!m_lib.load()) {
            qWarning() << "Everything::api, failed to load" << candidate
                       << m_lib.errorString();
            m_lib.unload();
            continue;
        }
        if (!resolveSymbols()) {
            qWarning() << "Everything::api," << candidate << "is not the Everything SDK";
            m_lib.unload();
            continue;
        }

        m_dllPath = QDir::cleanPath(QDir::fromNativeSeparators(candidate));
        if (m_getMajorVersion != nullptr) {
            m_version = QStringLiteral("%1.%2.%3")
                            .arg(m_getMajorVersion())
                            .arg(m_getMinorVersion ? m_getMinorVersion() : 0)
                            .arg(m_getRevision ? m_getRevision() : 0);
        }
        qInfo() << "Everything::api, loaded" << m_dllPath << "client" << m_version;
        return true;
    }

    qInfo() << "Everything::api, no Everything64.dll found in" << candidates.size()
            << "candidate locations";
    return false;
}

unsigned long EverythingApi::sortConstant(int sortMode) {
    switch (sortMode) {
    case 1:
        return SORT_DATE_MODIFIED_DESCENDING;
    case 2:
        return SORT_RUN_COUNT_DESCENDING;
    case 0:
    default:
        return SORT_NAME_ASCENDING;
    }
}

bool EverythingApi::query(const QString& text, const EverythingSettings& settings,
                          QList<EverythingHit>* hits, QString* errorText) {
    if (errorText != nullptr) {
        errorText->clear();
    }
    if (hits != nullptr) {
        hits->clear();
    }
    if (!isLoaded() || hits == nullptr) {
        if (errorText != nullptr) {
            *errorText = QStringLiteral("the Everything SDK is not loaded");
        }
        return false;
    }

    // QString::utf16() is a UTF-16 buffer, which is what the W entry points take
    // on Windows; the cast is the same one PlatformWin uses for LPCWSTR.
    m_setSearchW(reinterpret_cast<const wchar_t*>(text.utf16()));
    m_setMatchCase(0);
    m_setMatchPath(settings.matchPath ? 1 : 0);
    if (m_setMatchWholeWord != nullptr) {
        m_setMatchWholeWord(0);
    }
    m_setRegex(0);
    m_setOffset(0);

    // Folder hits are dropped after the query, so ask for a few more than needed
    // to keep the filter from starving the list. The cap keeps the reply small.
    unsigned long max = static_cast<unsigned long>(qMax(1, settings.maxResults));
    if (!settings.includeFolders) {
        max = qMin<unsigned long>(max * 4, 200);
    }
    m_setMax(max);

    if (m_setSort != nullptr) {
        m_setSort(sortConstant(settings.sortMode));
    }
    if (m_setRequestFlags != nullptr) {
        // File name + path, i.e. the SDK default, restated so the result loop
        // below can rely on both being present.
        m_setRequestFlags(REQUEST_FILE_NAME_AND_PATH);
    }

    if (m_queryW(1) == 0) {
        if (errorText != nullptr) {
            *errorText = errorCodeText(m_getLastError());
        }
        return false;
    }

    const unsigned long count = m_getNumResults();
    hits->reserve(static_cast<int>(qMin<unsigned long>(count, max)));

    for (unsigned long i = 0; i < count; ++i) {
        EverythingHit hit;
        hit.isFolder = m_isFolderResult(i) != 0;

        const unsigned long written = m_getResultFullPathNameW(
            i, m_pathBuffer.data(), static_cast<unsigned long>(m_pathBuffer.size()));
        // Some SDK builds return the written length, some the required length;
        // anything at or past the buffer size means the path was truncated and
        // is better read as a null terminated string.
        const int length = (written > 0 && written < static_cast<unsigned long>(m_pathBuffer.size()))
            ? static_cast<int>(written)
            : -1;
        hit.fullPath = QString::fromWCharArray(m_pathBuffer.constData(), length);
        if (!hit.fullPath.isEmpty()) {
            hits->push_back(hit);
        }
    }

    return true;
}

bool EverythingApi::isEverythingRunning(QString* errorText) {
    // One real query, one result: it is the only probe that also catches a
    // client that is running but refuses IPC from this process (started as
    // administrator, Lite build without IPC).
    EverythingSettings probe;
    probe.maxResults = 1;
    QList<EverythingHit> hits;
    return query(QString(), probe, &hits, errorText);
}

void EverythingApi::incRunCount(const QString& fullPath) {
    if (!isLoaded() || m_incRunCountFromFileNameW == nullptr || fullPath.isEmpty()) {
        return;
    }
    m_incRunCountFromFileNameW(reinterpret_cast<const wchar_t*>(fullPath.utf16()));
}

QString EverythingApi::errorCodeText(unsigned long code) {
    switch (code) {
    case 0:
        return QStringLiteral("no error");
    case 1:
        return QStringLiteral("out of memory");
    case 2:
        return QStringLiteral("IPC unavailable - Everything is not running, or it rejects IPC "
                              "from this process (running as administrator?)");
    case 3:
        return QStringLiteral("failed to register the query window class");
    case 4:
        return QStringLiteral("failed to create the query window");
    case 5:
        return QStringLiteral("failed to create the query thread");
    case 6:
        return QStringLiteral("invalid result index");
    case 7:
        return QStringLiteral("invalid call - SetReplyWindow missing before an async query");
    case 8:
        return QStringLiteral("result data was not requested");
    case 9:
        return QStringLiteral("bad parameter");
    default:
        return QStringLiteral("unknown error %1").arg(code);
    }
}

} // namespace launchy
