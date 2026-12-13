# How to use the Everything plugin

The **Everything** plugin lets Launchy search your files the way
[Everything](https://www.voidtools.com/) does — instantly, by name or by path, across
every drive. It is not a separate search box: the results simply show up in Launchy's
normal list, mixed in with your programs and other catalog entries.

This guide is for people who just want the feature to work. It assumes nothing about
how the plugin is built.

---

## What you need (three pieces, all free)

The plugin works by talking to a running copy of **Everything**. To make that happen you
need:

1. **Everything itself** — the desktop program, installed. It has to be running for
   Launchy to get answers, but you can let the plugin start it for you (see
   *Start Everything automatically* below). Download from <https://www.voidtools.com/>.
2. **The Everything SDK DLL** — a single file called `Everything64.dll`. This is *not*
   included with the Everything program; it ships separately in the SDK package
   (`Everything-SDK.zip`) from the same site.
3. **The plugin enabled** in Launchy's options.

You do **not** need the Everything program's window to be open — it just has to be
running. The little tray icon is enough.

> **Why the separate DLL?** The Everything *program* and the Everything *SDK* are two
> different downloads. The plugin can only talk to Everything through the SDK's
> `Everything64.dll`, and its license does not let us bundle that file with Launchy.
> So it is one extra download, but you only do it once.

---

## Step by step

### 1. Install and start Everything

* Download Everything from <https://www.voidtools.com/> and run the installer (or use
  the portable ZIP).
* Make sure it is running at least once: you should see a magnifying-glass icon in the
  system tray.
* Start it with Windows if you want it always available — there is an option for that
  inside Everything itself (Tools → Options → General → *Start Everything on system
  startup*). Alternatively, tick **Start Everything automatically** on the plugin's
  options page (step 4), and Launchy will launch it when it needs it.

### 2. Get the SDK DLL

1. Download `Everything-SDK.zip` from
   <https://www.voidtools.com/Everything-SDK.zip>.
2. Unzip it. The file you want is inside, at one of these spots depending on the
   version:
   * `Everything64.dll` (at the top level), or
   * `dll/Everything64.dll`, or
   * `x64/Everything64.dll`.

### 3. Put the DLL where Launchy can find it

Launchy looks for `Everything64.dll` automatically in several places. Pick whichever is
easiest:

| Where to put it | When to use this |
|-----------------|------------------|
| **Next to `Everything.exe`** (the folder where Everything is installed) | Best choice. Launchy already looks in Everything's own folder, and this keeps the SDK together with the program. |
| Inside Launchy's folder, or in a `plugins/Everything` subfolder | Works too, but you must find Launchy's install folder. |
| Anywhere, then tell Launchy the exact path | Use when you want to keep the SDK somewhere else. |

Launchy also checks the subfolders the SDK archive uses (`dll\`, `SDK\dll\`, `SDK\`,
`x64\`), so simply unpacking the whole `Everything-SDK.zip` into Everything's folder is
enough — you do not have to dig the DLL out and copy it by hand.

### 4. Enable the plugin in Launchy

1. Open Launchy and go to **Options**.
2. Find the **Plugins** page and tick **Everything**.
3. Switch to the **Everything** page. There are two paths on it, and both may be left
   empty:
   * **Everything64.dll** — empty means "find it automatically". If you put the DLL
     somewhere unusual, click **Browse...** and pick the file.
   * **Everything.exe** — empty means "find it automatically" too (Launchy checks
     `PATH`, the usual Program Files locations and Everything's registry entry). It is
     only used for auto-starting Everything, so you can ignore it unless you have a
     portable copy in an odd place.
4. Optionally tick **Start Everything automatically** (see the next section).
5. Click **OK**.

The options page tells you whether it worked, in three places rather than one line:

* Next to **Everything.exe:** — the `everything.exe` Launchy picked, or nothing if it
  found none.
* Next to **Everything64.dll:** — the DLL's full path plus the SDK version in
  parentheses. If this is empty, the SDK was not found, and the italic hint underneath
  reminds you where the DLL comes from.
* Below the auto-start box — `Everything: running` when Launchy can reach the running
  Everything program, or `Everything: not reachable - ...` with the reason. This line
  is hidden while the SDK is missing, because there is nothing to ask.

---

## Start Everything automatically

Tick **Start Everything automatically** if you do not want to keep Everything running
yourself. While that box is ticked, the plugin starts `everything.exe` in the
background — tray icon only, no search window — whenever it is about to search and
Everything is not answering. It does this once when you apply the options, and again on
the first query after the client has gone away.

Two limits worth knowing:

* It only works if Launchy knows where `everything.exe` is: either fill in the
  **Everything.exe** field or let Launchy find it. Nothing is started when that path is
  empty.
* It re-checks "is Everything up?" at most every five seconds, so a client that is still
  starting is not launched twice.

Auto-start is off by default. If you already run Everything at login, you do not need
it.

---

## Using it

Once it is set up, just type in Launchy as usual. When you type at least a couple of
letters (two by default), file matches from Everything appear in the list alongside
your normal results, marked as coming from the Everything plugin. Press Enter on one to
open it, exactly like any other Launchy result.

A few things worth knowing:

* **Short queries are skipped on purpose.** One letter would match half the disk, so
  the plugin waits for a longer query (the minimum is a setting).
* **Folders are included by default.** If you only want files, untick *Include folders*.
* **It records your launches.** When you open a file through Launchy, Everything notes
  it, so its own "most used" ordering gets smarter over time.
* **Typing a path is left to Launchy.** If what you typed looks like a path (`C:\...`,
  `~/...`, anything with a slash), Launchy's own file browsing takes over and the
  Everything query is skipped — two file lists for the same text would only conflict.

---

## The options, in plain words

Open **Options → Plugins → Everything**. The settings are:

| Setting | What it does |
|---------|--------------|
| **Everything.exe** | The path to the Everything client. Only used for *Start Everything automatically*. Leave empty to auto-detect, or browse to the file. |
| **Start Everything automatically** | Launch Everything in the background (tray only) when a query is about to run and Everything is not reachable. Off by default. |
| **Everything64.dll** | The path to the SDK DLL. Leave empty to auto-detect, or browse to the file. |
| **Maximum results** | How many file results this plugin may add to the list (0 turns the plugin off without removing it). |
| **Minimum query length** | How many letters you must type before it asks Everything. |
| **Result sort order** | *Name* / *Date modified (newest first)* / *Run count (most used first)*. Launchy still re-ranks the merged list, so this only breaks ties between equally good matches. |
| **Result weight** | Higher values push file results above other Launchy results. Leave at 0 for normal behaviour. |
| **Match the path, not just the file name** | Match your query against the full folder path, not only the file name. |
| **Include folders** | Also show folders that match. |
| **Search after Tab as well** | Normally the text after a Tab is an argument for the command before it; tick this to send it to Everything too. |

---

## If it is not working

The paths and the status line on the Everything options page are your first clue. Here is
how to read them.

| What you see | What it means | What to do |
|--------------|---------------|------------|
| The **Everything64.dll** line is empty and the italic hint is visible | Launchy cannot locate the SDK DLL. | Re-check step 2–3: did you download the SDK and place `Everything64.dll` next to `Everything.exe` (or browse to it in the options)? |
| The **Everything.exe** line is empty | No `everything.exe` was found. Results can still work while Everything runs; only auto-start is unavailable. | Browse to `everything.exe`, or leave it if you start Everything yourself. |
| The DLL line shows a path but **Everything: not reachable - ...** | The DLL is loaded, but Launchy cannot talk to Everything. | Make sure the Everything program is actually running (tray icon present), or tick **Start Everything automatically**. If it is running and still unreachable, one of you may be running as administrator while the other is not — run both at the same level. |
| Everything is running, but no file results appear | The plugin is loaded but something in the settings is filtering everything out. | Check **Minimum query length** (type more letters) and **Maximum results** (not 0). Remember short queries and path-like text are deliberately skipped. |
| Auto-start does nothing | The `everything.exe` path is unknown, or the box is unticked. | Fill in **Everything.exe** (or confirm Launchy found it) and tick the box. It fires on *OK* and on the next query, not on a timer. |

---

## Troubleshooting quick list

* **Everything is not running** — the plugin only adds results while Everything is
  alive in the background. Start it, set it to launch at login, or tick **Start
  Everything automatically**.
* **Running as administrator** — if Launchy runs elevated but Everything does not (or
  the other way around), Windows blocks the connection between them. Run both elevated,
  or both normally.
* **The SDK DLL is the wrong one** — `Everything64.dll` is the 64-bit one. A 32-bit
  `Everything32.dll` will not do on a 64-bit Launchy.
* **After changing a path, click OK** — the plugin reloads the DLL and re-detects
  `everything.exe` when you apply the options. Editing the field alone changes nothing.
