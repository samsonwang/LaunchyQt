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

#include "gui.h"

namespace launchy {

namespace EverythingOption {
const char* const MAX_RESULTS = "everything/maxResults";
const char* const MIN_QUERY_LENGTH = "everything/minQueryLength";
const char* const SORT_MODE = "everything/sortMode";
const char* const MATCH_PATH = "everything/matchPath";
const char* const INCLUDE_FOLDERS = "everything/includeFolders";
const char* const QUERY_AFTER_TAB = "everything/queryAfterTab";
const char* const USAGE = "everything/usage";
const char* const DLL_PATH = "everything/dllPath";
} // namespace EverythingOption

namespace {

// A query above this is not worth the wait: it means Everything is rebuilding
// its index, or the client was just started from a cold cache.
const qint64 SLOW_QUERY_MS = 250;
const int SLOW_QUERY_LIMIT = 3;
const int CACHE_LIMIT = 32;

} // namespace

Everything::Everything()
    : m_pluginName(QStringLiteral("Everything")),
      m_gui(nullptr),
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
}

void Everything::init() {
    readSettings();
    m_cache.clear();
    m_cacheOrder.clear();
    m_slowQueries = 0;

    const QString configured = g_settings->value(EverythingOption::DLL_PATH).toString();
    if (!m_api.load(configured)) {
        // An ordinary state, not a failure: without the SDK DLL there is simply
        // nothing to ask. The options page tells the user where to put it.
        qInfo() << "Everything::init, plugin idle: no Everything64.dll";
        return;
    }

    QString error;
    if (!m_api.isEverythingRunning(&error)) {
        qWarning() << "Everything::init, Everything does not answer:" << error;
    }
}

QString Everything::statusText() {
    if (!m_api.isLoaded()) {
        return tr("Everything64.dll not found - unzip Everything-SDK.zip and point the path below "
                  "at it, or leave it next to Everything.exe.");
    }

    QString text = tr("DLL: %1").arg(m_api.dllPath());
    if (!m_api.version().isEmpty()) {
        text += QStringLiteral("  (") + m_api.version() + QLatin1String(")");
    }

    QString error;
    if (m_api.isEverythingRunning(&error)) {
        text += QLatin1String("\n") + tr("Everything: running");
    }
    else {
        text += QLatin1String("\n") + tr("Everything: not reachable - %1").arg(error);
    }
    return text;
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
        m_gui = new Gui(statusText(), parent);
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
