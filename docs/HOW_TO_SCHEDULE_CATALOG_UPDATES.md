# How to schedule catalog updates

Launchy keeps an index of the files and programs you can launch (`catalog.json`). It
refreshes that index on start, when you press `F5`, and on a timer (every 30
minutes by default). This guide shows how to get a refresh at a **fixed time of day**,
in two ways:

* the **built-in daily rebuild** — one check box in the options, no scheduling software
  involved (this is what most people want);
* the **command line** — for when something outside Launchy has to be the trigger, e.g. a
  backup script or a central scheduler.

---

## 0. The built-in daily rebuild (start here)

1. Options → **System**.
2. Tick **Also rebuild catalog daily at** and pick a time, e.g. `04:00`.
3. OK. It takes effect immediately, no restart.

It rebuilds **once, on that minute** (a check runs every minute, and a tick that arrives a
little late still counts). Two endings are possible:

* **Launchy is not running at 04:00** — or the machine stays asleep until the morning. That
  day is skipped and is never replayed: starting Launchy at 09:12 does not rebuild. The
  catalog is rebuilt on every start anyway, so the next chance is tomorrow's 04:00.
* **You are using the computer at 04:00** — the rebuild waits for ten idle minutes, like the
  automatic timer, and keeps asking once a minute until it gets its chance. It will not
  interrupt your typing, and it will not drop the run either.

Any rebuild that finishes at or after the target settles the day, whichever trigger ran it:
pressing `F5` at 04:01 keeps the schedule quiet until tomorrow.

The rest of this guide is the command line alternative. Reach for it only when the
trigger has to come from outside Launchy, or when you need the rebuild to happen at the
exact minute even while you are working — the built-in one tries at that minute only,
and gives up if you are busy.

## 1. What the command does

```bat
"C:\Program Files\Launchy\Launchy.exe" --update-catalog
```

* It looks for a running Launchy that uses the **same configuration directory**.
* If one is running, it drops a one-line request next to the index and exits.
  The running Launchy notices the request and rebuilds the index — no window appears,
  no focus is taken.
* If none is running, it does nothing and exits. There is no "warm up the index for
  next time" mode; the next start rebuilds normally anyway.
* It never writes the index itself. `catalog.json` has exactly one writer: the running
  Launchy. The command only asks.

It takes about a tenth of a second and needs no desktop session, so it is safe in a
cron job or a scheduled task.

## 2. Do you need it?

Probably not, unless one of these applies:

* You keep Launchy running for days and want a refresh at a predictable time, e.g. right
  after a nightly backup or file sync.
* You turned the automatic timer off (Options → **Auto rescan catalog every** *N*
  *minutes*, unchecked or set to zero) and still want a daily refresh.
* You need the rebuild at the exact minute, even while you are working. Both the
  automatic timer and the built-in daily schedule wait for ten idle minutes first; only
  the command line rebuilds as soon as the request arrives — the flip side being a few
  seconds of CPU right at the scheduled minute, so pick a time when you are away.

## 3. Before you start

* **A build that knows the option.** Any build from 2026-11-21 onward. On an older build
  `--update-catalog` is silently ignored and the launcher just starts; see
  §8 for how to tell.
* **The same user account** that runs Launchy. The configuration directory lives in that
  user's profile, so a task running as another account (or as `SYSTEM`) looks in the
  wrong place and reports "skipped".
* **The same profile.** If you start Launchy with `-profile work`, pass the same
  `-profile work` to the command. One task per profile.
* **Launchy actually running** when the task fires. That is the whole point: the request
  is delivered to a live instance.
* Use the **same executable** that is running. A portable copy in another folder has its
  own configuration directory (`<exe folder>\config`), so the two cannot see each other.

## 4. Try it by hand first

**Windows** (the executable is a GUI program, so it prints nothing; read the exit code):

```powershell
$p = Start-Process -FilePath "C:\Program Files\Launchy\Launchy.exe" `
                   -ArgumentList "--update-catalog" -Wait -PassThru
$p.ExitCode
```

**Linux** (wherever you installed the binary):

```bash
/opt/launchy/launchy --update-catalog; echo "exit=$?"
```

Then look at the log:

| System  | Log file |
|---------|----------|
| Windows | `%TEMP%\Launchy\catalog-update.log` |
| Linux   | `/tmp/Launchy/catalog-update.log` (under `$TMPDIR` when set) |

You should see one line per run:

```
2026-11-21 10:09:29.430 [default] posted nonce=1795225104471-14612
2026-11-21 10:09:31.115 [default] skipped, no live instance owns C:/Users/me/AppData/Roaming/Launchy/catalog.lock
```

`posted` means a live Launchy took the request. `skipped` means nobody was there to take
it. With Launchy running, the index file should get a fresh timestamp within a few
seconds:

```
%APPDATA%\Launchy\catalog.json          (installed, Windows)
<exe folder>\config\catalog.json        (portable)
~/.launchy/catalog.json                 (Linux)
```

If you use a profile, everything moves under `profiles\<name>\` inside that directory.

### Exit codes

| Code | Meaning |
|------|---------|
| `0`  | Request delivered, **or** no instance was running so it was skipped. |
| `1`  | Real failure: configuration directory could not be determined, or the lock file could not be used. |

"Nothing was running" deliberately counts as success: a scheduled task that fires while
the launcher is closed is normal, and a red entry in the task history every night would
only teach you to ignore the task.

## 5. Schedule it

### Windows Task Scheduler (GUI)

1. **Task Scheduler → Action → Create Task** (not *Create Basic Task*).
2. **General** — name it `Launchy: refresh catalog`, and keep
   **Run only when user is logged on**. Do not choose "whether user is logged on or not":
   Launchy cannot be running without a logged-on session, so the task would always skip.
3. **Triggers → New → Daily**, 04:00 (or whenever you are away).
4. **Actions → New → Start a program**:
   * Program: `C:\Program Files\Launchy\Launchy.exe`
   * Add arguments: `--update-catalog` (add `-profile work` if you use a profile)
   * Start in: `C:\Program Files\Launchy`
5. **Conditions** — on a laptop, clear **Start the task only if the computer is on AC power**.
6. **Settings** — keep **Allow task to be run on demand** (that is how you test it) and
   **If the task is already running, do not start a new instance**.

### Windows Task Scheduler (one command, same result)

```bat
schtasks /Create /TN "Launchy: refresh catalog" /SC DAILY /ST 04:00 ^
  /TR "\"C:\Program Files\Launchy\Launchy.exe\" --update-catalog"
```

Add `/F` to overwrite an existing task with the same name.

### Linux (cron)

```cron
0 4 * * * /opt/launchy/launchy --update-catalog >>/tmp/launchy-cron.log 2>&1
```

cron jobs run without a desktop session. That is fine — the command needs none — but it
does mean the request only lands if the Launchy you started in your desktop session is
still running.

### More than one profile

Every profile has its own configuration directory and therefore its own request file and
lock, so each one needs its own task:

```bat
schtasks /Create /TN "Launchy: refresh catalog (work)" /SC DAILY /ST 04:10 ^
  /TR "\"C:\Program Files\Launchy\Launchy.exe\" --update-catalog -profile work"
```

## 6. Watch it work

**Log file** — one line per run, appended. The file is shared by all profiles, which is
why every line starts with `[profile]`:

```
2026-11-22 04:00:00.123 [default] posted nonce=1795396800123-4812
2026-11-22 04:00:00.146 [work] skipped, no live instance owns C:\Users\me\AppData\Roaming\Launchy\profiles\work\catalog.lock
```

The same directory is one click away in Launchy: **Options → the "open log directory"
button**. It holds `launchy.log` too, but that one belongs to the launcher and is
truncated on every start — the update log is separate and append-only.

**Task history** — in Task Scheduler, *Last Run Result*:

| Result | Meaning |
|--------|---------|
| `0x0` | Delivered, or skipped because Launchy was not running. |
| `0x1` | The command failed; the log line says why. |

`%TEMP%` may be cleaned by the system or a cleanup tool, so the log is not a permanent
audit trail. For long-term history use the task scheduler's own result field or your
system's event log.

## 7. Remove it

```bat
schtasks /Delete /TN "Launchy: refresh catalog" /F
```

```bash
crontab -e      # delete the line
```

## 8. Troubleshooting

| Symptom | Cause and fix |
|---------|---------------|
| No new line in `catalog-update.log`, and no side effects | The task never ran. Check *Last Run Result*, the trigger time, and that the path in the action is correct. |
| No new line in `catalog-update.log`, and a second Launchy showed up in the tray | The build predates the option: an unknown switch is ignored and the launcher starts normally. Upgrade, then retest. |
| Always `skipped` although Launchy is open | Different configuration directory. Check that the task runs as the same Windows user (`%APPDATA%\Launchy` vs. another account), uses the same `-profile`, and points at the same executable — a portable copy keeps its settings in `<exe folder>\config`. |
| Always `skipped` right after upgrading | The running instance is the old build: it does not hold `catalog.lock` yet. Restart Launchy once. |
| Log says `posted` but the index is unchanged | A rebuild was already running when the request arrived; the request is dropped on purpose, since that run is fresher than the request. Harmless. |
| Exit code `1` | The configuration directory could not be resolved (broken installation, unreadable ini) or the lock file cannot be created in it (permissions). The log line names which one. |
| Task result `0x0`, nothing rebuilt, machine idle all night | Launchy was not running. The command does not start it — by design. |
| A short CPU spike at the scheduled minute | Expected: the request forces a rebuild even if you are using the computer, whereas the automatic timer waits for ten minutes of idleness. Move the schedule to a quieter time. |

## 9. Files involved

| File | Location | Written by | Purpose |
|------|----------|-----------|---------|
| `catalog.json` | configuration directory | Launchy only | The index itself |
| `catalog.lock` | configuration directory | Launchy, for its whole lifetime | Lets the command tell "a launcher is running" from "nobody is there"; removed on normal exit, and a file left behind by a crash is reclaimed by the next run immediately |
| `catalog.update` | configuration directory | the command | The request: a timestamp + process id |
| `catalog-update.log` | `%TEMP%\Launchy` / `/tmp/Launchy` | the command | One line per run |

Design notes, including why the command never writes the index and why "skipped" counts
as success, are in the source: `src/Launchy/CatalogUpdateCommand.cpp` (the process entry
point and its exit codes) and `src/Launchy/CatalogUpdateChannel.h` (the request file).
