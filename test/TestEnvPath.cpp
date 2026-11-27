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

#include <QtTest>

#include <QList>
#include <QPair>
#include <QString>

#include "Platform/EnvPath.h"

using namespace launchy;

namespace {

using Variables = QList<QPair<QString, QString>>;

// The Windows layout this has to deal with: the profile contains the roaming
// and local app data folders, so the same path matches three variables.
Variables windowsVars() {
    Variables vars;
    vars << qMakePair(QString("USERPROFILE"), QString("C:/Users/me"))
         << qMakePair(QString("APPDATA"), QString("C:/Users/me/AppData/Roaming"))
         << qMakePair(QString("PROGRAMDATA"), QString("C:/ProgramData"));
    return vars;
}

} // namespace

class TestEnvPath : public QObject {
    Q_OBJECT

private slots:
    void mostSpecificVariableWins();
    void keepsTheSeparatorsOfTheInput();
    void matchesWholeSegmentsOnly();
    void isCaseInsensitive();
    void exactPathBecomesTheVariable();
    void unchangedWhenNothingMatches();
    void ignoresEmptyValues();
    void ignoresRootValue();
};

void TestEnvPath::mostSpecificVariableWins() {
    // %APPDATA% is a suffix of %USERPROFILE% and the list has them the other way
    // round: the longest value has to be chosen regardless of order.
    QCOMPARE(compactEnvironmentPath("C:/Users/me/AppData/Roaming/Microsoft/Windows/Start Menu",
                                    windowsVars()),
             QString("%APPDATA%/Microsoft/Windows/Start Menu"));

    QCOMPARE(compactEnvironmentPath("C:/Users/me/Desktop", windowsVars()),
             QString("%USERPROFILE%/Desktop"));

    QCOMPARE(compactEnvironmentPath("C:/ProgramData/Microsoft/Windows/Start Menu",
                                    windowsVars()),
             QString("%PROGRAMDATA%/Microsoft/Windows/Start Menu"));
}

void TestEnvPath::keepsTheSeparatorsOfTheInput() {
    QCOMPARE(compactEnvironmentPath("C:\\Users\\me\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu",
                                    windowsVars()),
             QString("%APPDATA%\\Microsoft\\Windows\\Start Menu"));
}

void TestEnvPath::matchesWholeSegmentsOnly() {
    // A sibling folder whose name merely starts with the same letters must not
    // be folded into the variable.
    QCOMPARE(compactEnvironmentPath("C:/Users/melanie/Desktop", windowsVars()),
             QString("C:/Users/melanie/Desktop"));
    QCOMPARE(compactEnvironmentPath("C:/ProgramDataBackup/x", windowsVars()),
             QString("C:/ProgramDataBackup/x"));
}

void TestEnvPath::isCaseInsensitive() {
    QCOMPARE(compactEnvironmentPath("c:\\users\\Me\\appdata\\roaming\\x", windowsVars()),
             QString("%APPDATA%\\x"));
}

void TestEnvPath::exactPathBecomesTheVariable() {
    QCOMPARE(compactEnvironmentPath("C:/Users/me/AppData/Roaming", windowsVars()),
             QString("%APPDATA%"));
}

void TestEnvPath::unchangedWhenNothingMatches() {
    QCOMPARE(compactEnvironmentPath("D:/Portable", windowsVars()),
             QString("D:/Portable"));
    QCOMPARE(compactEnvironmentPath("utilities/", windowsVars()),
             QString("utilities/"));
    QCOMPARE(compactEnvironmentPath(QString(), windowsVars()), QString());
}

void TestEnvPath::ignoresEmptyValues() {
    // A variable that is not set must not match the empty prefix of every path
    Variables vars;
    vars << qMakePair(QString("UNSET"), QString())
         << qMakePair(QString("APPDATA"), QString("C:/Users/me/AppData/Roaming"));

    QCOMPARE(compactEnvironmentPath("C:/Users/me/AppData/Roaming/x", vars),
             QString("%APPDATA%/x"));
    QCOMPARE(compactEnvironmentPath("D:/Portable", vars), QString("D:/Portable"));
}

void TestEnvPath::ignoresRootValue() {
    // A variable pointing at "/" (or a drive-less root) would swallow every
    // absolute path and store it as a single reference.
    Variables vars;
    vars << qMakePair(QString("ROOT"), QString("/"));

    QCOMPARE(compactEnvironmentPath("/usr/share/launchy", vars),
             QString("/usr/share/launchy"));
}

QTEST_APPLESS_MAIN(TestEnvPath)

#include "TestEnvPath.moc"
