/*
LaunchyQt

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

namespace launchy {

struct StartupOption;

// `launchy --update-catalog`: ask the instance that owns this configuration
// directory to rebuild its catalog, then exit.
//
// Deliberately not the launcher: no QApplication, no window system, no catalog,
// no plugins and no Python. It has to work from cron (no DISPLAY) and from a
// Windows scheduled task started whether or not the user is logged on, and it
// has to return in a fraction of a second. It also never writes catalog.json --
// the GUI is the only writer of that file, and this command only drops a
// request next to it.
//
// Returns the process exit code: 0 when the request was delivered OR when there
// was no instance to deliver it to (nothing to pre-warm), 1 on a real failure
// (settings, lock file, request file). See docs/CATALOG_UPDATE_COMMAND.md.
int runCatalogUpdateCommand(int argc, char* argv[], const StartupOption& option);

} // namespace launchy
