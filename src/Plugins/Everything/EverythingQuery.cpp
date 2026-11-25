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

#include "EverythingQuery.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>

namespace launchy {

bool EverythingQuery::shouldQuery(const QString& text, int segmentCount,
                                  const EverythingSettings& settings) {
    if (settings.maxResults <= 0) {
        return false;
    }

    const QString query = text.trimmed();
    if (query.isEmpty()) {
        return false;
    }
    if (query.size() < settings.minQueryLength) {
        return false;
    }

    // With more than one segment the last one is an argument for whatever the
    // first one selected ("cmd <tab> dir"), so file hits would compete with that
    // command's own suggestions. Opt-in, because some users do want files there.
    if (segmentCount > 1 && !settings.queryAfterTab) {
        return false;
    }

    if (looksLikeAbsolutePath(query)) {
        return false;
    }

    return true;
}

QString EverythingQuery::buildQuery(const QString& text) {
    // Passed through untouched apart from surrounding whitespace: Everything's
    // operators are a feature, not something to escape.
    return text.trimmed();
}

bool EverythingQuery::looksLikeAbsolutePath(const QString& text) {
    // Same shape of test as FileSearch::looksLikePath(), which is the code that
    // will actually browse the directory: if that one takes the text, this one
    // must stay out of the way.
    const QString path = QDir::fromNativeSeparators(text.trimmed());

    // "http://..." only looks like a path because of its slashes.
    if (path.contains(QLatin1String("://"))) {
        return false;
    }
    if (path.contains(QLatin1Char('/'))) {
        return true;
    }
    // A bare drive letter, "C:".
    if (path.size() == 2 && path.at(0).isLetter() && path.at(1) == QLatin1Char(':')) {
        return true;
    }
    // A home reference such as "~" or "~/documents".
    if (path.startsWith(QLatin1Char('~'))) {
        return true;
    }

    return false;
}

QString EverythingQuery::normalizePath(const QString& path) {
    return QDir::cleanPath(QDir::fromNativeSeparators(path)).toLower();
}

QList<CatItem> EverythingQuery::toCatalogItems(const QList<EverythingHit>& hits,
                                               const QString& pluginName,
                                               const EverythingSettings& settings) {
    QList<CatItem> items;
    if (settings.maxResults <= 0) {
        return items;
    }

    for (const EverythingHit& hit : hits) {
        if (items.size() >= settings.maxResults) {
            break;
        }
        if (hit.isFolder && !settings.includeFolders) {
            continue;
        }
        if (hit.fullPath.isEmpty()) {
            continue;
        }

        // The path is used exactly as Everything returned it (native
        // separators), because it is also what the shell is asked to open and
        // what the icon extractor reads; converting it here would only make the
        // item disagree with the catalog's own paths.
        QString shortName = QFileInfo(hit.fullPath).fileName();
        if (shortName.isEmpty()) {
            // Drives and other path-shaped items have no file name of their own.
            shortName = hit.fullPath;
        }

        // iconPath is the file itself: IconExtractor turns that into the same
        // shell icon the file manager would show. The short name keeps its
        // extension so ".txt" and ".docx" stay distinguishable in the list.
        CatItem item(hit.fullPath, shortName, pluginName, hit.fullPath);
        item.usage = settings.usage;
        items.push_back(item);
    }

    return items;
}

void EverythingQuery::appendUnique(QList<CatItem>& results,
                                   const QList<CatItem>& items) {
    QSet<QString> known;
    known.reserve(results.size() + items.size());
    for (const CatItem& existing : results) {
        known.insert(normalizePath(existing.fullPath));
    }

    for (const CatItem& item : items) {
        const QString key = normalizePath(item.fullPath);
        if (key.isEmpty() || known.contains(key)) {
            continue;
        }
        known.insert(key);
        results.push_back(item);
    }
}

} // namespace launchy
