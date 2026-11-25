/*
LaunchyQt
Copyright (C) 2018 Samson Wang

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
#include <QPoint>

namespace launchy {

// general
extern const char*      OPTION_VERSION;
extern const int        OPTION_VERSION_DEFAULT;

extern const char*      OPTION_POS;
extern const QPoint     OPTION_POS_DEFAULT;

extern const char*      OPTION_HOTKEY;
extern const int        OPTION_HOTKEY_DEFAULT;

extern const char*      OPTION_HOTKEYMOD;
extern const int        OPTION_HOTKEYMOD_DEFAULT;

extern const char*      OPTION_HOTKEYKEY;
extern const int        OPTION_HOTKEYKEY_DEFAULT;

extern const char*      OPTION_IGNORE_FULL_SCREEN;
extern const bool       OPTION_IGNORE_FULL_SCREEN_DEFAULT;

extern const char*      OPTION_ALWAYSSHOW;
extern const bool       OPTION_ALWAYSSHOW_DEFAULT;

extern const char*      OPTION_ALWAYSTOP;
extern const bool       OPTION_ALWAYSTOP_DEFAULT;

extern const char*      OPTION_HIDEIFLOSTFOCUS;
extern const bool       OPTION_HIDEIFLOSTFOCUS_DEFAULT;

extern const char*      OPTION_ALWAYSCENTER;
extern const int        OPTION_ALWAYSCENTER_DEFAULT;

extern const char*      OPTION_DRAGMODE;
extern const bool       OPTION_DRAGMODE_DEFAULT;

extern const char*      OPTION_SCREEN_INDEX;
extern const int        OPTION_SCREEN_INDEX_DEFAULT;

extern const char*      OPTION_HIDE_TRAY_ICON;
extern const bool       OPTION_HIDE_TRAY_ICON_DEFAULT;

extern const char*      OPTION_APPSTYLE;
extern const char*      OPTION_APPSTYLE_DEFAULT;

extern const char*      OPTION_DECORATETEXT;
extern const bool       OPTION_DECORATETEXT_DEFAULT;

extern const char*      OPTION_SEARCH_MODE;
extern const int        OPTION_SEARCH_MODE_DEFAULT;

extern const char*      OPTION_AUTOSUGGESTDELAY;
extern const int        OPTION_AUTOSUGGESTDELAY_DEFAULT;

extern const char*      OPTION_NUMVIEWABLE;
extern const int        OPTION_NUMVIEWABLE_DEFAULT;

extern const char*      OPTION_NUMRESULT;
extern const int        OPTION_NUMRESULT_DEFAULT;

extern const char*      OPTION_MAXITEMSINHISTORY;
extern const int        OPTION_MAXITEMSINHISTORY_DEFAULT;

extern const char*      OPTION_CONDENSEDVIEW;
extern const int        OPTION_CONDENSEDVIEW_DEFAULT;

extern const char*      OPTION_OPAQUENESS;
extern const int        OPTION_OPAQUENESS_DEFAULT;

extern const char*      OPTION_FADEIN;
extern const int        OPTION_FADEIN_DEFAULT;

extern const char*      OPTION_FADEOUT;
extern const int        OPTION_FADEOUT_DEFAULT;

extern const char*      OPTION_RESOLVE_SYM_LINK;
extern const bool       OPTION_RESOLVE_SYM_LINK_DEFAULT;

// skin
extern const char*      OPTION_SKIN;
extern const char*      OPTION_SKIN_DEFAULT;

// plugin
extern const char*      OPTION_PLUGIN_EXTRA_DIRECTORY;

// update
extern const char*      OPTION_UPDATE_CHECK_ON_STARTUP;
extern const bool       OPTION_UPDATE_CHECK_ON_STARTUP_DEFAULT;

extern const char*      OPTION_UPDATE_CHECK_ON_STARTUP_DELAY;
extern const int        OPTION_UPDATE_CHECK_ON_STARTUP_DELAY_DEFAULT;

extern const char*      OPTION_UPDATE_CHECK_INTERVAL;
extern const int        OPTION_UPDATE_CHECK_INTERVAL_DEFAULT;

extern const char*      OPTION_UPDATE_LAST_CHECK;
extern const char*      OPTION_UPDATE_LAST_CHECK_DEFAULT;

// proxy
extern const char*      OPTION_PROXY_TYPE;
extern const int        OPTION_PROXY_TYPE_DEFAULT;

extern const char*      OPTION_PROXY_SERVER_NAME;
extern const char*      OPTION_PROXY_SERVER_NAME_DEFAULT;

extern const char*      OPTION_PROXY_SERVER_PORT;
extern const char*      OPTION_PROXY_SERVER_PORT_DEFAULT;

extern const char*      OPTION_PROXY_REQUIRE_PASSWORD;
extern const bool       OPTION_PROXY_REQUIRE_PASSWORD_DEFAULT;

extern const char*      OPTION_PROXY_USERNAME;
extern const char*      OPTION_PROXY_USERNAME_DEFAULT;

extern const char*      OPTION_PROXY_PASSWORD;
extern const char*      OPTION_PROXY_PASSWORD_DEFAULT;

// system
extern const char*      OPTION_REBUILDTIMER;
extern const int        OPTION_REBUILDTIMER_DEFAULT;

// Daily rebuild schedule. Independent of OPTION_REBUILDTIMER, which is a
// relative interval: the two rules can be on at the same time and each one
// triggers its own rebuild.
extern const char*      OPTION_REBUILDSCHEDULE;
extern const bool       OPTION_REBUILDSCHEDULE_DEFAULT;

extern const char*      OPTION_REBUILDSCHEDULE_TIME;
extern const char*      OPTION_REBUILDSCHEDULE_TIME_DEFAULT;

// Wall-clock time (ISO 8601) of the last rebuild that completed. Persisted so
// that a second start on the same day does not rebuild again; written on every
// completed rebuild and reaches the ini with the rest of the settings.
extern const char*      OPTION_LASTREBUILD;
extern const char*      OPTION_LASTREBUILD_DEFAULT;

extern const char*      OPTION_SHOWHIDDENFILES;
extern const bool       OPTION_SHOWHIDDENFILES_DEFAULT;

extern const char*      OPTION_SHOWNETWORK;
extern const bool       OPTION_SHOWNETWORK_DEFAULT;

extern const char*      OPTION_DEBUG_LOG;
extern const bool       OPTION_DEBUG_LOG_DEFAULT;

extern const char*      OPTION_LANGUAGE;
extern const char*      OPTION_LANGUAGE_DEFAULT;

} // namespace launchy
