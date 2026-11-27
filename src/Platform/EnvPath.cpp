/*
LaunchyQt
Copyright (C) 2026 Samson Wang

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program. If not, see <http://www.gnu.org/licenses/>.
*/

#include "EnvPath.h"

#include <QDir>

#include <algorithm>

namespace launchy {

namespace {

// The value as a comparable path: '/' separators, no trailing separators. Both
// forms are the same length, because '\' and '/' are both one character -- that
// is what lets the remainder be cut out of the path the caller passed in.
QString comparableRoot(const QString& value) {
    QString root = QDir::fromNativeSeparators(value);
    while (root.length() > 1 && root.endsWith('/')) {
        root.chop(1);
    }
    return root;
}

} // namespace

QString compactEnvironmentPath(const QString& path,
                               const QList<QPair<QString, QString>>& variables) {
    if (path.isEmpty()) {
        return path;
    }

    const QString normalized = QDir::fromNativeSeparators(path);

    QList<QPair<QString, QString>> candidates;
    for (int i = 0; i < variables.count(); ++i) {
        const QString root = comparableRoot(variables[i].second);
        // "/" would match every absolute path and fold it into a single
        // variable reference; an empty value matches nothing.
        if (root.isEmpty() || root == "/") {
            continue;
        }
        candidates.append(qMakePair(variables[i].first, root));
    }

    // Longest value first: the most specific variable has to win, otherwise a
    // path under %APPDATA% would be stored as %USERPROFILE%\AppData\Roaming\...
    // and the order the caller happened to build the list in would decide.
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const QPair<QString, QString>& a,
                        const QPair<QString, QString>& b) {
                         return a.second.length() > b.second.length();
                     });

    for (int i = 0; i < candidates.count(); ++i) {
        const QString& root = candidates[i].second;
        const bool exact = normalized.compare(root, Qt::CaseInsensitive) == 0;
        if (!exact && !normalized.startsWith(root + '/', Qt::CaseInsensitive)) {
            continue;
        }

        QString variable;
        variable += QLatin1Char('%');
        variable += candidates[i].first;
        variable += QLatin1Char('%');
        return variable + path.mid(root.length());
    }

    return path;
}

} // namespace launchy
