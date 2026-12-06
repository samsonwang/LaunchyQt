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

#include "Everything.h"

#include <QDebug>
#include <QElapsedTimer>

#include "PluginInterface/PluginMsg.h"
#include "PluginInterface/Runtime.h"

#include "EverythingWidget.h"

namespace launchy {

namespace EverythingOption {
const char* const MAX_RESULTS = "Everything/MaxResults";
const char* const MIN_QUERY_LENGTH = "Everything/MinQueryLength";
const char* const SORT_MODE = "Everything/SortMode";
const char* const MATCH_PATH = "Everything/MatchPath";
const char* const INCLUDE_FOLDERS = "Everything/IncludeFolders";
const char* const QUERY_AFTER_TAB = "Everything/QueryAfterTab";
const char* const USAGE = "Everything/Usage";
const char* const DLL_PATH = "Everything/DllPath";
const char* const EXE_PATH = "Everything/ExePath";
const char* const AUTO_START = "Everything/AutoStart";
} // namespace EverythingOption

namespace {

// A query above this is not worth the wait: it means Everything is rebuilding
// its index, or the client was just started from a cold cache.
const qint64 SLOW_QUERY_MS = 250;
const int SLOW_QUERY_LIMIT = 3;
const int CACHE_LIMIT = 32;

// Re-probe "is Everything running" at most this often while the client is
// still coming up; launching it takes a moment before it answers IPC.
const qint64 AUTO_START_COOLDOWN_MS = 5000;

} // namespace

Everything::Everything()
    : m_pluginName(QStringLiteral("Everything")),
      m_gui(nullptr),
      m_autoStart(false),
      m_slowQueries(0) {
}

Everything::~Everything() {
}

void Everything::getName(QString* name) {
    *name = m_pluginName;
}

void Everything::readSettings() {
    m_settings.maxResults = qBound(0, g_settings->value(EverythingOption::MAX_RESULTS, 10).toInt(), 100);
    m_settings.minQueryLength = qBound(1, g_settings->value(EverythingOption::MIN_QUERY_LENGTH, 2).toInt(), 20);
    m_settings.sortMode = qBound(0, g_settings->value(EverythingOption::SORT_MODE, 0).toInt(), 2);
    m_settings.matchPath = g_settings->value(EverythingOption::MATCH_PATH, false).toBool();
    m_settings.includeFolders = g_settings->value(EverythingOption::INCLUDE_FOLDERS, true).toBool();
    m_settings.queryAfterTab = g_settings->value(EverythingOption::QUERY_AFTER_TAB, false).toBool();
    m_settings.usage = qBound(0, g_settings->value(EverythingOption::USAGE, 0).toInt(), 50000);
    m_autoStart = g_settings->value(EverythingOption::AUTO_START, false).toBool();
}

void Everything::init() {
    readSettings();
    m_cache.clear();
    m_cacheOrder.clear();
    m_slowQueries = 0;
    m_autoStartCooldown = QElapsedTimer();

    const QString configured = g_settings->value(EverythingOption::DLL_PATH).toString();
    if (!m_api.load(configured)) {
        // An ordinary state, not a failure: without the SDK DLL there is simply
        // nothing to ask. The options page tells the user where to put it.
        qInfo() << "Everything::init, plugin idle: no Everything64.dll";
        return;
    }

    m_exePath = m_api.findEverythingExe(
        g_settings->value(EverythingOption::EXE_PATH).toString());

    QString error;
    if (!m_api.isEverythingRunning(&error)) {
        qWarning() << "Everything::init, Everything does not answer:" << error;
        // Start the client right away so it is up by the time the first query
        // is typed, instead of paying the start-up cost on that keystroke.
        ensureEverythingRunning();
    }
}

void Everything::ensureEverythingRunning() {
    if (!m_autoStart || m_exePath.isEmpty()) {
        return;
    }

    // The probe is a real IPC query; do not pay for it on every keystroke, and
    // give a freshly launched client a moment to answer before trying again.
    if (m_autoStartCooldown.isValid()
        && m_autoStartCooldown.elapsed() < AUTO_START_COOLDOWN_MS) {
        return;
    }
    m_autoStartCooldown.start();

    QString error;
    if (m_api.isEverythingRunning(&error)) {
        return;
    }

    // -startup: Everything runs in the background (tray) and answers IPC, which
    // is exactly what the plugin needs -- no search window popping up.
    qInfo() << "Everything::ensureEverythingRunning, launching" << m_exePath;
    runProgram(m_exePath, QStringLiteral("-startup"));
}

QString Everything::dllStatusText() {
    // The label next to "Everything64.dll:" shows the resolved DLL path (and
    // version). When the SDK is missing the hint below explains instead.
    if (!m_api.isLoaded()) {
        return QString();
    }

    QString text = m_api.dllPath();
    if (!m_api.version().isEmpty()) {
        text += QStringLiteral("  (") + m_api.version() + QLatin1String(")");
    }
    return text;
}

QString Everything::runStatusText() {
    // Without the SDK there is no client to ask, so there is no run status to
    // show either; the DLL line above already says why nothing works.
    if (!m_api.isLoaded()) {
        return QString();
    }

    QString error;
    if (m_api.isEverythingRunning(&error)) {
        return tr("Everything: running");
    }
    return tr("Everything: not reachable - %1").arg(error);
}

QString Everything::cacheKey(const QString& text) const {
    // Only what changes the answer; the usage knob does not, it is applied to
    // the items after the conversion.
    return QStringLiteral("%1|%2|%3|%4|%5")
        .arg(text)
        .arg(m_settings.maxResults)
        .arg(m_settings.sortMode)
        .arg(m_settings.matchPath ? 1 : 0)
        .arg(m_settings.includeFolders ? 1 : 0);
}

bool Everything::queryHits(const QString& text, QList<EverythingHit>* hits) {
    const QString key = cacheKey(text);
    const QHash<QString, QList<EverythingHit>>::const_iterator cached = m_cache.constFind(key);
    if (cached != m_cache.constEnd()) {
        *hits = cached.value();
        return true;
    }

    QList<EverythingHit> fresh;
    QString error;
    if (!m_api.query(EverythingQuery::buildQuery(text), m_settings, &fresh, &error)) {
        // Not cached: everything failed, and the next keystroke is a new chance.
        qWarning() << "Everything::queryHits, query failed for" << text << ":" << error;
        return false;
    }

    m_cache.insert(key, fresh);
    m_cacheOrder.append(key);
    while (m_cacheOrder.size() > CACHE_LIMIT) {
        m_cache.remove(m_cacheOrder.takeFirst());
    }

    *hits = fresh;
    return true;
}

void Everything::getResults(QList<InputData>* inputData, QList<CatItem>* results) {
    if (!m_api.isLoaded() || inputData == nullptr || results == nullptr || inputData->isEmpty()) {
        return;
    }

    const QString text = inputData->last().getText();
    if (!EverythingQuery::shouldQuery(text, inputData->count(), m_settings)) {
        return;
    }
    if (m_slowQueries >= SLOW_QUERY_LIMIT) {
        return;
    }

    // The plugin is about to ask the client for results; make sure the client
    // is up before the query that would otherwise come back empty.
    ensureEverythingRunning();

    QElapsedTimer timer;
    timer.start();

    QList<EverythingHit> hits;
    if (!queryHits(text, &hits)) {
        return;
    }

    const qint64 elapsed = timer.elapsed();
    if (elapsed > SLOW_QUERY_MS) {
        ++m_slowQueries;
        qWarning() << "Everything::getResults, slow query, ms:" << elapsed
                   << "text:" << text << "slow:" << m_slowQueries;
    }
    else {
        m_slowQueries = 0;
    }

    const QList<CatItem> items = EverythingQuery::toCatalogItems(hits, m_pluginName, m_settings);
    const int before = results->count();
    EverythingQuery::appendUnique(*results, items);

    qDebug() << "Everything::getResults, text:" << text << "hits:" << hits.size()
             << "added:" << (results->count() - before) << "ms:" << elapsed;
}

void Everything::launchItem(QList<InputData>* inputData, CatItem* item) {
    Q_UNUSED(inputData)

    if (item == nullptr || item->fullPath.isEmpty()) {
        return;
    }

    // Let Everything record the launch: its own run history is what the "run
    // count" sort mode reads back, and it is how a file picked from Launchy
    // rises to the top of the next Everything search.
    m_api.incRunCount(item->fullPath);

    // The shell's default verb, not a named one: runProgram() passes the same
    // NULL verb, so a folder opens in whatever file manager owns the default
    // (a third-party replacement included), exactly like a Verby directory item.
    runProgram(item->fullPath, QString());
}

void Everything::doDialog(QWidget* parent, QWidget** newDlg) {
    if (m_gui == nullptr) {
        m_gui = new EverythingWidget(dllStatusText(), m_exePath, runStatusText(),
                                     m_api.isLoaded(), parent);
        *newDlg = m_gui;
    }
}

void Everything::endDialog(bool accept) {
    // The widget is owned by its parent (the option dialog's plugin box); the
    // parent deletes it when the page is torn down, so the plugin only drops the
    // non-owning pointer and must not delete or close it here.
    if (accept && m_gui != nullptr) {
        m_gui->writeOptions();
        init();
    }
    m_gui = nullptr;
}

int Everything::msg(int msgId, void* wParam, void* lParam) {
    bool handled = false;
    switch (msgId) {
    case MSG_INIT:
        init();
        handled = true;
        break;
    case MSG_GET_NAME:
        getName((QString*)wParam);
        handled = true;
        break;
    case MSG_GET_RESULTS:
        getResults((QList<InputData>*)wParam, (QList<CatItem>*)lParam);
        handled = true;
        break;
    case MSG_LAUNCH_ITEM:
        launchItem((QList<InputData>*)wParam, (CatItem*)lParam);
        handled = true;
        break;
    case MSG_DO_DIALOG:
        doDialog((QWidget*)wParam, (QWidget**)lParam);
        handled = true;
        break;
    case MSG_END_DIALOG:
        endDialog(wParam != 0);
        handled = true;
        break;
    default:
        break;
    }

    return handled;
}

} // namespace launchy
