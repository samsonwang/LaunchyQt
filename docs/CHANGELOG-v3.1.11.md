# LaunchyQt v3.1.11 Changelog

**Release date**: 2026-12-12
**Previous release**: v3.1.10 (2026-11-15)
**Scope**: 14 commits, 92 files, +8142 / -1996

This release is about *keeping the catalog fresh* and *configuring the plugins*.
The catalog can now be rebuilt on a daily schedule of your choosing, and a new
`--update-catalog` command lets Task Scheduler or cron ask the running launcher
to do it without starting a second Launchy. Catalog directories are now spelled
with Windows environment variables (`%APPDATA%\...`) instead of your account
name. A new **Everything** plugin searches every drive by file name, every
bundled plugin finally has an options page, and Verby learns to select the file
it opens when Explorer is your file manager. Behind the scenes: the ten
translation files are complete again, five outdated Python plugins are no longer
built, and the test suite grew from 22 to 27 suites.

---

## Highlights

- **Daily catalog rebuild at a time you pick** (Settings → General → "Rebuild
  catalog daily at"), off by default, and it still waits for the system to be idle.
- **`launchy --update-catalog`** — a fraction-of-a-second maintenance command for
  Task Scheduler / cron, documented in `docs/HOW_TO_SCHEDULE_CATALOG_UPDATES.md`.
- **New Everything plugin**: whole-drive instant file search, mixed into the
  normal result list. Needs the Everything client plus its SDK DLL
  (`docs/HOW_TO_USE_EVERYTHING_PLUGIN.md`).
- **Catalog directories use environment variables** — a fresh profile is written
  as `%APPDATA%\Microsoft\Windows\Start Menu\Programs` instead of
  `C:\Users\<you>\...`, so settings survive an account rename or a copy to
  another machine.
- **Every bundled plugin has an options page** — Verby, Tasky, UWPApp, Everything
  (C++) and Chrono, Camel, WeekNum (Python).
- **Verby opens third-party file managers correctly**, and selects the file when
  the handler is Explorer.
- **All ten translations are complete** (0 unfinished entries).
- **Five retired Python plugins are no longer built or shipped**: Birdie, Edge,
  DiryPy, Shortie, TranslatorPy.

---

## New Features

### Catalog

- **Daily rebuild schedule** (`1. schedule catalog updates option`)
  Settings → General → "Rebuild catalog daily at [HH:mm]", default off, default
  time `04:00`. It is independent of the existing *interval* rebuild (`Rebuild
  catalog every N minutes`): both rules can be on at once and each fires its own
  rebuild. The rule is a wall-clock moment rather than a countdown — the widget
  re-reads the clock once a minute (`CatalogSchedule`, a pure Qt Core unit) and
  accepts a tick up to two minutes after the target, which covers a late event
  loop without becoming the catch-up this feature deliberately never does. A
  rebuild that lands on the target but is vetoed because the user is at the
  keyboard stays *owed* and is retried, but only until midnight — the debt never
  moves to the next day's target. Completion (any trigger, not just the
  schedule) is recorded in `GenOps/lastRebuild`, so a second start on the same
  day does not rebuild again.
- **`launchy --update-catalog`** (`1. schedule catalog updates option`)
  Asks the instance that owns the same configuration directory to rebuild its
  catalog, then exits. It is not the launcher: no `QApplication`, no window
  system, no catalog, no plugins, no Python, so it works with no desktop session
  at all and returns in a fraction of a second. It also never writes
  `catalog.json` — the GUI stays the only writer. Exit code 0 means the request
  was delivered *or* that there was no instance to deliver it to (nothing to
  pre-warm); 1 is a real failure. Accepts `-profile`. It keeps its own
  `catalog-update.log` and therefore does not open `launchy.log`, which would
  truncate the log of the GUI that is running right now.
- **The request and the lock files** (`1. schedule catalog updates option`)
  The GUI takes `catalog.lock` (a `QLockFile` with `staleLockTime` 0, because a
  launcher keeps it for days) and watches `catalog.update` for a nonce. A request
  already on disk at startup is adopted as the baseline instead of replayed —
  that start is the freshest state there is. `launchy --update-catalog` probes
  the lock, writes a nonce when somebody is there, and never waits for an
  acknowledgement in either direction.
- **Catalog directories spelled with environment variables**
  (`use windows environment variables in catalog`)
  `PlatformWin::defaultCatalogDirectories` folds its CSIDL paths into
  `%APPDATA%`, `%LOCALAPPDATA%`, `%USERPROFILE%`, `%PROGRAMDATA%`, `%PUBLIC%` and
  `%SYSTEMROOT%` (longest value wins, whole path segment, case-insensitive;
  `compactEnvironmentPath`, tested by `TestEnvPath`), and the catalog builder
  expands them before indexing (`PlatformBase::expandEnvironmentVars`). A
  directory that matches no variable — a Desktop redirected to `D:\` — keeps its
  absolute path. `utilities\` stays relative. Linux and the inert platform return
  paths unchanged, so the seam stays symmetric.
- **Nothing rewrites your paths behind your back.** Loading and saving store
  names exactly as configured. The one action that may replace a stored name is
  the "add default directories" button: an entry that names a built-in folder but
  spells it with the current account's absolute path takes over the `%VAR%`
  spelling (never the reverse, and an entry that already uses a variable keeps
  it). The comparison itself expands both sides, so a `%APPDATA%` entry is not
  duplicated by its absolute counterpart.

### Everything plugin

- **New plugin: instant whole-drive file search** (`2. everything plugin`)
  Nothing new to learn: file hits simply appear in the normal result list next to
  your programs. Everything's own query language (space = AND, `|` = OR, `!` =
  NOT, wildcards, `ext:`, `file:`, `path:`) is passed through untouched — nothing
  is escaped or re-quoted — so it is useful from a launcher as well.
- **The SDK DLL is loaded at run time** with `QLibrary`, never statically
  imported: if `Everything64.dll` is missing the plugin loses its results and
  nothing else fails, and Launchy still starts on a machine without it.
- **Options page** (Settings → Plugins → Everything): `Everything.exe` and
  `Everything64.dll` paths with Browse buttons and a status line that says
  whether the client and the DLL were found; *Start Everything automatically*
  (launches the client with `-startup` when a query arrives and the client is not
  running, with a cooldown so a slow start is not retried on every keystroke);
  maximum results (0 turns the plugin off without unloading it); minimum query
  length; Everything's own sort order (name / date modified / run count); match
  the path as well as the file name; include folders; query after Tab as well;
  and a result weight (0 keeps file results interleaved with the catalog by match
  quality, a high value wins the usage tie-break).
- **No duplicate rows.** A path-like query (`C:\...`, `\\server\share`, `~`) is
  left to the existing directory browser instead of being sent to Everything,
  and hits whose normalized path the results already hold are skipped.
- **Guide**: `docs/HOW_TO_USE_EVERYTHING_PLUGIN.md` explains the three pieces
  (Everything client, SDK DLL, plugin), where to put the DLL, and how to read the
  status line.

### Verby

- **Open containing folder now selects the file** (`feature: verby plugin open
  folder and select target`)
  When Explorer is the registered handler for folders, the verb opens the folder
  with `/select,"<file>"` so the target is highlighted. Any third-party file
  manager has no portable "select" syntax, so there the folder is simply opened
  instead of being handed a parameter it would misread as a path. Whether the
  handler is Explorer is resolved the way the shell does it: the default verb of
  `Folder\shell`, then its command under `Folder\shell\<verb>\command`, in both
  registry views, compared by executable file name.
- **Each verb has its own enable switch** (`improve: plugin config widget`)
  Run as admin, Open containing folder, Open shortcut folder, Copy path to
  clipboard, File properties and Directory properties can be turned off
  individually, all on by default.

### Plugin options pages

- **Tasky** — *Maximum results* (0 = unlimited, shown as "Unlimited") and *Match
  the program name too* (typing `notepad` reaches a window whose title says
  nothing useful). The cap is now applied *after* ranking by match score with a
  stable sort, instead of keeping the first N windows in Z-order.
- **UWPApp** — first options page at all: a short explanation and a *Rescan
  applications* button that requests a catalog rebuild when the dialog is
  accepted.
- **Everything** — see above.
- **Chrono** — *Format* (Full `2d 3h 4m 5s`, JIRA `2d 3h 4m`, or total seconds)
  and *Copy to clipboard*.
- **Camel** — the separator used by *Join* and by *Split* is configurable
  (it was a hardcoded comma).
- **WeekNum** — *Week starts on* Monday or Sunday, and *Date format* localized
  (`5/12`) or ISO (`2026-12-05`). The week-boundary arithmetic was rewritten with
  a modulo so Sunday no longer wraps to the following Monday.

---

## Fixes

- **Verby still could not open a third-party file manager** (`fix: verby plugin
  support third party explorer`) — the fix v3.1.10 shipped did not work. The
  folder verbs named the
  literal `open` verb, but a file manager that replaces Explorer leaves
  `Directory\shell\open` alone: it registers its own verb (`xplorer2`'s
  `open_x2`) and makes *that* the progid default. A stock Windows has no `open`
  command under `Directory` at all and `Folder\shell\open` points at
  `Explorer.exe`, so naming it explicitly always landed on Explorer. Both folder
  verbs now pass `lpVerb = NULL` (the default verb) through one shared helper,
  which is also what `runProgram()` does — a folder opened from a verb result and
  one opened from the catalog are handed to the same handler.
- **Tasky truncated the wrong windows** (`improve: plugin config widget`)
  The result cap used to keep whatever enumeration order produced; it now sorts
  by match score first (stable, so Z-order survives among equals) and cuts after
  that.
- **CodeQL: weak hash and dead credential code removed** (`fix: CodeQL analysis
  warning`). `translator.py` lost its unused `md5sum()` helper and the entire
  `BaiduTranslator` class, whose only purpose was to sign requests with an
  account-specific MD5 digest.
- **CI packaging checks no longer misreport plugin-local modules**
  (`fix: github ci build`). The import audit now derives the set of "modules that
  ship as plugin sources" by scanning the copied tree for `.py` files and
  `__init__.py` packages, instead of a hand-maintained list — so adding or
  renaming a Python plugin file can no longer fail the build.
- **CI stays in step with the disabled-plugin set** (`fix: git ci build
  failure`). The packaging verifier reads `LAUNCHY_DISABLED_PLUGINS` back from
  `CMakeCache.txt` instead of re-listing the retired plugins itself.
- **Artifacts are uploaded with full compression** (`improve: option dialog
  control widget size`). `compression-level` went from 0 to 9: `upload-artifact`
  always re-wraps its input in a ZIP that cannot be switched off, so the previous
  setting only made that wrapper larger.

---

## Interface and Localisation

- **All ten translations are complete** (`improve: translations`): de, es, fr, it,
  ja, nl, pt, ru, zh_CN and zh_TW now carry **0** `unfinished` entries, including
  the strings v3.1.10 left behind (search mode, open log folder, catalog
  directories, the reworked Credits page) and everything this release added.
- **Options dialog controls keep their size** (`improve: option dialog control
  widget size`): the interval spin box, the new time edit and the plugin pages
  are laid out with fixed-width controls and maximum sizes instead of stretching
  with the window; the plugin page's grid gives the list and the option area a
  2:1 row stretch.
- **Two labels were renamed**: "Also rebuild catalog daily at" became "Rebuild
  catalog daily at" (it is not an add-on to the interval rule anymore), and
  "Portable mode (USB stick)" became "Portable mode".

---

## Plugins summary (what changed per plugin)

| Plugin | Change |
|--------|--------|
| Everything | **new** — whole-drive file search through the Everything SDK |
| Verby | default-verb fix, folder open selects the file, per-verb switches |
| Tasky | maximum results, program-name matching, score-based truncation |
| UWPApp | first options page with a rescan button |
| Chrono | format and clipboard are now options |
| Camel | Join/Split separator is configurable |
| WeekNum | first day of week and date format are options; boundary fix |
| WebSearchPy | default engines trimmed to the ones that still work (`ii` → `bi`, Baidu/Baidu Translate/Baidu Maps/Taobao/JD/Suning removed) |
| TranslatorPy | retired (see below) |

Retired by default (`improve: disable some plugins`): **Birdie, Edge, DiryPy,
Shortie, TranslatorPy**. Their sources stay in the tree; the new
`LAUNCHY_DISABLED_PLUGINS` cache variable keeps them out of the build *and* out of
the deploy tree (a native plugin's CMake block is skipped, a Python plugin's
folder is not copied), and `-DLAUNCHY_DISABLED_PLUGINS=` restores the old
behaviour.

---

## Build and Engineering

- **`LAUNCHY_DISABLED_PLUGINS`** (semicolon-separated, cached) is the single
  place that decides which plugins exist in a build. Native plugins are wrapped in
  `if (NOT "<Name>" IN_LIST LAUNCHY_DISABLED_PLUGINS)`, Python plugins are
  removed from the copy list. The CI packaging verifier reads the same variable
  from the cache.
- **27 test suites** (was 22): `TestCatalogSchedule` (the schedule rule, pure
  functions), `TestCatalogUpdateChannel` (the lock and the request channel, both
  plain Qt Core), `TestEverything` (hit → catalog-item mapping, query building),
  `TestEverythingLive` (loads the SDK DLL and talks to a running client; skips,
  does not fail, when either is absent) and `TestEnvPath`
  (`compactEnvironmentPath`). `TestSettingsManager` gained the catalog-directory
  cases, `TestStartupOption` the `--update-catalog` parsing.
- **`/IGNORE:4099` for the app target**: `qtmain.lib` is a prebuilt object with
  no shipped PDB, and the linker looks for one as soon as `/DEBUG` is on. The
  warning is silenced by number because the PDB only exists if Qt is rebuilt from
  source.
- **Plugin options pages are one pattern now**: a `*Widget` class owning its
  `.ui` (Verby's `Gui`/`dlg.ui` and Tasky's inline layout were replaced by
  `VerbyWidget`/`VerbyWidget.ui` and `TaskyWidget`/`TaskyWidget.ui`), QSettings
  keys declared in one `XxxOption` namespace in the plugin's own header so the
  page and the result builder cannot drift, and the plugin keeps only a
  non-owning pointer to the widget. Python plugins do the same through
  `shiboken2.wrapInstance` / `getCppPointer`: they hand Launchy a real `QWidget*`
  and read their settings through `launchy.settings`, with defaults declared in
  one dict and invalid values reset on read.
- **Docs**: `README.org` was refreshed (exact toolchain in the badges, search
  modes, JSON storage, scheduled rebuild, language list, plugin list, a "build
  from source" section), plus the two new guides mentioned above.
- **`dist/win/Utilities/UsefulScripts/ToggleAppTheme.vbs`** is a small helper that
  flips the Windows apps light/dark setting, useful when checking a skin under
  both themes.

---

## Upgrade Notes

1. **Your catalog directories are untouched.** Existing `launchy.ini` entries keep
   their spelling; only a brand-new profile gets the `%VAR%` form, and only the
   "add default directories" button converts an absolute path to `%APPDATA%\...`.
   If you hand-edited a path, it stays exactly as you wrote it.
2. **The daily rebuild is off by default.** Turn it on in Settings → General and
   pick a time. It shares the 10-minute idle requirement with the interval rule,
   and it does not catch up: a day Launchy was not running at that moment is
   simply skipped (the catalog is rebuilt on every start anyway).
3. **`--update-catalog` needs a running instance to do anything.** With no GUI
   holding the lock it exits 0 and does nothing, which is the intended answer for
   "nothing to pre-warm". Use `-profile <name>` to address a profile other than
   the default one; the request and lock files live in that profile's
   configuration directory.
4. **The Everything plugin is optional and inactive until configured.** Install
   the Everything client, download the SDK for `Everything64.dll`, point the
   plugin at it if it is not in a standard place, and tick the plugin on the
   Plugins page. Without the DLL the plugin simply contributes no results.
5. **Five plugins are gone from the build**: Birdie, Edge, DiryPy, Shortie and
   TranslatorPy. If you used one of them, rebuild with
   `-DLAUNCHY_DISABLED_PLUGINS=` (or a shorter list) — the sources are still in
   `src/Plugins/`.
6. **WebSearchPy's default engines changed**: Bing is now `bi` (was `ii`) and the
   Baidu / Taobao / JD / Suning defaults were dropped. An existing
   `websearch.ini` is not rewritten, so previously configured engines keep
   working; only the defaults offered to a new installation differ.
7. **Plugin results may be capped differently in Tasky.** If you set a maximum,
   which windows survive the cap is now decided by match quality rather than
   Z-order.
