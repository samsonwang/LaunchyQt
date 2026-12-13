/*
Launchy: Application Launcher
Copyright (C) 2007-2010  Josh Karlin, Simon Capewell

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

#include "CatalogRanking.h"

#include <algorithm>

#include <QDebug>

namespace launchy {

// Case-insensitive subsequence test: every character of 'word' must appear, in
// order, somewhere inside 'name'. Both strings are expected to be lower case
// already.
bool matchWordHelper(const QString& name, const QString& word) {
    if (word.isEmpty())
        return true;
    int cur = 0;
    int wlen = word.size();
    for (QChar c : name) {
        if (c == word[cur]) {
            if (++cur >= wlen)
                return true;
        }
    }
    return false;
}

// Count how many pre-split, pre-lowered query words are subsequences of the
// item's search name (or its transliterated form). Used to rank items when the
// whole query is not a contiguous substring (e.g. out-of-order, multi-word).
// The caller is responsible for splitting/toLowering the query once; passing the
// word list in avoids re-splitting on every rank comparison.
int countMatchWords(const CatItem& item, const QStringList& lowerWords) {
    int count = 0;
    for (const QString& word : lowerWords) {
        if (word.isEmpty())
            continue;
        if (matchWordHelper(item.searchName, word) ||
            matchWordHelper(item.searchNameTrans, word))
            ++count;
    }
    return count;
}

QStringList splitQueryWords(const QString& text) {
    return text.split(' ', QString::SkipEmptyParts);
}

// Precomputed ranking keys for one matched item. Building these ONCE per item
// (instead of recomputing them on every std::sort comparison) is the whole point
// of the sort-key cache: a single sort compares each item O(log n) times,
// so without caching the same indexOf()/matchWordHelper() results are recomputed
// dozens of times per item.
CatalogRank makeRank(const CatItem& item, const QString& searchText,
                     const QStringList& lowerWords) {
    CatalogRank r;
    r.item = &item;
    r.exactEqual = (item.searchName == searchText ||
                    item.searchNameTrans == searchText);
    r.findPos = std::min(item.searchName.indexOf(searchText),
                         item.searchNameTrans.indexOf(searchText));
    r.usage = item.usage;
    r.priority = item.priority;
    r.nameLen = item.shortName.size();
    // Only needed when neither name contains the query as a contiguous substring;
    // the comparator never reads wordMatches otherwise, so skip the work.
    r.wordMatches = (r.findPos == -1)
        ? countMatchWords(item, lowerWords)
        : 0;
    return r;
}

bool rankBefore(const CatalogRank& a, const CatalogRank& b, int matchLen) {
    // Items with negative usage are lowest priority
    if (a.usage < 0 && b.usage >= 0)
        return false;
    if (b.usage < 0 && a.usage >= 0)
        return true;

    // Plugin-declared priority, straight after the demotion check. A derived
    // answer ("0x00ff" answering "255") never contains the query, so no
    // match-quality rule could ever put it above a file whose name does; the
    // plugin has to say so explicitly, and this key is where it is honoured.
    // It stays below the demotion check: an item the user demoted is last no
    // matter what its plugin thinks. Priority is also how one plugin orders its
    // own rows (CalcyPy: dec -> hex -> oct -> bin -> size).
    if (a.priority != b.priority)
        return a.priority > b.priority;

    // Exact match between search text and item name has highest priority
    if (a.exactEqual && !b.exactEqual)
        return true;
    if (!a.exactEqual && b.exactEqual)
        return false;

    const int localFind = a.findPos;
    const int otherFind = b.findPos;

    if (matchLen == 1) {
        // Match at the start
        if (localFind == 0 && otherFind != 0)
            return true;
        else if (localFind != 0 && otherFind == 0)
            return false;

        // Higher usage
        if (a.usage != b.usage)
            return a.usage > b.usage;
    }

    // Contiguous text anywhere in the item name
    if (localFind != -1 && otherFind == -1)
        return true;
    else if (localFind == -1 && otherFind != -1)
        return false;

    if (localFind != -1 && otherFind != -1) {
        // Both contain the query as a contiguous substring:
        // Higher usage
        if (a.usage != b.usage)
            return a.usage > b.usage;

        // Contiguous text nearer the start of the item name
        if (localFind < otherFind)
            return true;
        else if (otherFind < localFind)
            return false;
    }
    else {
        // Neither item contains the whole query as a contiguous substring
        // (typical for out-of-order / multi-word queries).
        //
        // Usage is compared before the word count. A plugin result carries the
        // answer instead of the typed query in its name (CalcyPy answers "12+3"
        // with an item named "15"), so it matches none of the query words and
        // every catalog match would outrank it on the word count alone. Plugins
        // that do not set CatItem::priority (DiryPy stamps 50000/50001, Tasky
        // 50000 - score) rely on usage here. Items with equal usage - the common
        // case for catalog entries that were never launched - still get the
        // multi-word ranking below.
        //
        // Swapping these two comparisons was the v3.1.9 regression (b4c9392):
        // see test/TestCatalogSearch.cpp, usageBeatsWordCount().
        if (a.usage != b.usage)
            return a.usage > b.usage;

        // Rank by how many query words match, so closer matches surface first
        if (a.wordMatches != b.wordMatches)
            return a.wordMatches > b.wordMatches;
    }

    // Favour shorter item names
    if (a.nameLen < b.nameLen)
        return true;
    if (a.nameLen > b.nameLen)
        return false;

    // Absolute tiebreaker to prevent loops
    return a.item->fullPath < b.item->fullPath;
}

// Builds the query words once per comparison -- the price of not caching the
// keys, paid on the small lists this comparator is used for.
bool CatItemCompareWithMatch(CatItem& left, CatItem& right, const QString& match) {
    const QStringList words = splitQueryWords(match);
    return rankBefore(makeRank(left, match, words), makeRank(right, match, words),
                      match.size());
}

CatItemCompareWithPromotion::CatItemCompareWithPromotion(
    const QString& query, const PromotionLookup& promote)
    : m_query(query) {
    // The one history lookup of the whole sort: the comparator is duplicated by
    // std::sort as it likes, so it must not ask again.
    if (promote && promote(query, m_promotedShort, m_promotedFull)) {
        m_hasPromoted = true;
        qDebug() << "CatItemCompareWithPromotion, history promotes:" << m_promotedFull;
    }
}

bool CatItemCompareWithPromotion::isPromoted(const CatItem& item) const {
    return m_hasPromoted
        && item.shortName == m_promotedShort
        && item.fullPath == m_promotedFull;
}

bool CatItemCompareWithPromotion::operator()(CatItem& left, CatItem& right) const {
    // Key 1: the command this exact query ran last time. When only one of the
    // two is that command the answer is already decided; otherwise both are (or
    // neither is) and the ranking policy decides. "Promoted" is a predicate on
    // a single item, so this stays a strict weak ordering.
    if (m_hasPromoted) {
        const bool leftPromoted = isPromoted(left);
        const bool rightPromoted = isPromoted(right);
        if (leftPromoted != rightPromoted) {
            return leftPromoted;
        }
    }

    // Key 2: match and usage, from the one policy function.
    return CatItemCompareWithMatch(left, right, m_query);
}

} // namespace launchy
