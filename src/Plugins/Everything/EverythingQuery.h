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

#include <QList>
#include <QString>

#include "PluginInterface/CatalogItem.h"

namespace launchy {

// One Everything hit reduced to what a launcher needs: where the item lives and
// whether it is a folder. The SDK's types stay out of this struct on purpose --
// the mapping below is plain Qt and is what test/TestEverything.cpp drives, so
// it can be exercised without Windows, without Everything and without a query.
struct EverythingHit {
    QString fullPath;
    bool isFolder;
};

// The knobs that decide which hits become catalog items and how much they are
// worth in the shared ranking. Read from g_settings by the plugin, handed to
// EverythingApi for the query and to the mapping below for the conversion.
struct EverythingSettings {
    // How many items this plugin adds at most, after filtering.
    int maxResults;
    // Shorter queries are not worth a round trip ("a" would match everything).
    int minQueryLength;
    // 0 name ascending, 1 date modified descending, 2 run count descending.
    int sortMode;
    // Let Everything match the path as well, not just the file name.
    bool matchPath;
    // Whether folder hits are turned into items.
    bool includeFolders;
    // Query after a Tab as well ("cmd <tab> foo"), off by default: there the
    // last segment is an argument for the command in the first one.
    bool queryAfterTab;
    // CatItem::usage stamped on every item. 0 keeps the natural interleaving
    // with the catalog; a positive value is the only way a plugin result can
    // win rankBefore()'s usage branch, so this is the "put files first" knob.
    int usage;

    EverythingSettings()
        : maxResults(10),
          minQueryLength(2),
          sortMode(0),
          matchPath(false),
          includeFolders(true),
          queryAfterTab(false),
          usage(0) {
    }
};

class EverythingQuery {
public:
    // Whether this keystroke should reach Everything at all.
    static bool shouldQuery(const QString& text, int segmentCount,
                            const EverythingSettings& settings);

    // The string handed to Everything. Kept as typed: Everything's own language
    // (space = AND, | = OR, ! = NOT, wildcards, ext:, file:, path:) is useful in
    // a launcher, so nothing is escaped or re-quoted here.
    static QString buildQuery(const QString& text);

    // True for "C:\...", "\\server\share" and "~", i.e. for the texts
    // LaunchyWidget already browses with FileSearch. Everything is skipped there
    // so the two stages do not list the same directory.
    static bool looksLikeAbsolutePath(const QString& text);

    // Everything hits -> catalog items, capped at settings.maxResults and
    // filtered by settings.includeFolders. pluginName is the plugin's own name:
    // LaunchyWidget routes a launch back to the plugin that owns the item by it.
    static QList<CatItem> toCatalogItems(const QList<EverythingHit>& hits,
                                         const QString& pluginName,
                                         const EverythingSettings& settings);

    // Appends only the items whose path the results do not hold yet. Comparison
    // is on the normalized path: the catalog may already carry the same file
    // under a different short name, and a duplicate row is worse than a missing
    // one.
    static void appendUnique(QList<CatItem>& results, const QList<CatItem>& items);

    // "C:\Foo\Bar" and "c:/foo/bar/" are the same file for comparison purposes.
    static QString normalizePath(const QString& path);
};

} // namespace launchy
