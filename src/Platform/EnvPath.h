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

#pragma once

#include <QList>
#include <QPair>
#include <QString>

namespace launchy {

// The inverse of expanding: rewrite the leading part of 'path' that equals one
// of the given environment variable values as "%NAME%", so a stored path keeps
// working when the account is renamed or the profile moves to another machine.
//
// The %NAME% spelling is a Windows concept (APPDATA, USERPROFILE, PROGRAMDATA,
// ...); PlatformLinux folds nothing. This unit stays Qt Core only on purpose so
// it compiles and is testable headless, which is why it does not live next to
// the Win32 wrappers in Platform/Windows.
//
// 'variables' is a list of (name, value) pairs in any order. The LONGEST
// matching value wins, so "%APPDATA%" is chosen over "%USERPROFILE%" for
// C:\Users\me\AppData\Roaming\... . Matching is case-insensitive and only on
// whole path segments ("C:/Users/me" never matches "C:/Users/melanie"), an
// empty value matches nothing, and a path nothing matches is returned
// unchanged. Only the prefix is rewritten, the rest keeps the separators it
// came with.
QString compactEnvironmentPath(const QString& path,
                               const QList<QPair<QString, QString>>& variables);

} // namespace launchy
