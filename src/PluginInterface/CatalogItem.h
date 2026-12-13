/*
Launchy: Application Launcher
Copyright (C) 2007-2009  Josh Karlin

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

#include <QString>

#include "Runtime.h"

class QJsonObject;

/**
\brief CatItem (Catalog Item) stores a single item in the index
*/
namespace launchy {

class LAUNCHY_EXPORT CatItem {
public:
    /** The full path of the indexed item */
    QString fullPath;

    /** The abbreviated name of the indexed item
        It is a name without path and suffix */
    QString shortName;

    /** The transformed name of the indexed item,
        searchName is the lower form of shortName
        searchNameTrans is prepared to search and match non-English letters */
    QString searchName;
    QString searchNameTrans;

    /** A path to an icon for the item */
    QString iconPath;

    /** How many times this item has been called by the user */
    int usage;

    /** Ranking priority of the item, higher sorts earlier.
     *
     * This is a plugin's way of saying "I am the answer, not a match": a
     * calculator row is named after the result ("0x00ff" for "255"), so it can
     * never contain the typed query and would otherwise lose to every file
     * whose name does. The catalog leaves it at 0; a plugin that produces
     * derived rows decides their order among themselves with it.
     *
     * Not serialized (catItemToJson): it describes this answer to this query,
     * and a plugin regenerates its rows on every search.
     */
    int priority;

    /** The plugin name of the creator of this CatItem */
    QString pluginName;

    /** This is unused, and meant for plugin writers and future extensions
        !!! consider remove in the future*/
    void* data;

public:
    CatItem();

    CatItem(const QString& full, bool isDir = false);

    CatItem(const QString& full, const QString& shortN);

    CatItem(const QString& full, const QString& shortN, const QString& plugin);

    /** This is the constructor most used by plugins
    \param full The full path of the file to execute
    \param shortN The abbreviated name for the entry
    \param id Your plugin id (0 for Launchy itself)
    \param iconPath The path to the icon for this entry
    \warning It is usually a good idea to append ".your_plugin_name" to the end of
             the full parameter so that there are not multiple items in the index
             with the same full path.
    */
    CatItem(const QString& full, const QString& shortN,
            const QString& plugin, const QString& iconPath);

public:
    bool operator==(const CatItem& other) const;
    bool operator!=(const CatItem& other) const;

    /** Convert short name to search name */
    static QString convertSearchName(const QString& shortName);

    // Serialize to/from a JSON object. Only the fields that cannot be
    // recomputed are stored (fullPath, shortName, iconPath, pluginName,
    // usage); searchName / searchNameTrans are derived from shortName by the
    // constructor, exactly like every other CatItem creation path. priority is
    // deliberately not stored, see the field's own comment.
    LAUNCHY_EXPORT friend QJsonObject catItemToJson(const CatItem& item);
    LAUNCHY_EXPORT friend bool catItemFromJson(const QJsonObject& obj, CatItem& item);
};

} // namespace launchy
