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

1. **Everything itself** — the desktop program, installed and *running* in the background
   (it sits in the system tray). Download from <https://www.voidtools.com/>.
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
* Make sure it is running: you should see a magnifying-glass icon in the system tray.
* Start it with Windows if you want it always available — there is an option for that
  inside Everything itself (Tools → Options → General → *Start Everything on system
  startup*).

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

If you unzipped the SDK into its own folder and then copied just `Everything64.dll`
next to `Everything.exe`, you are done with this step.

### 4. Enable the plugin in Launchy

1. Open Launchy and go to **Options**.
2. Find the **Plugins** page and tick **Everything**.
3. On the Everything page you can leave **Everything64.dll** empty — that means
   "find it automatically". If you put the DLL somewhere unusual, paste or browse to
   its full path here.
4. Click **OK**.

The status line at the top of the Everything options page tells you whether it worked.
You are looking for two things:

* `DLL: ...` with a path and version — the SDK was found and loaded.
* `Everything: running` — Launchy can reach the running Everything program.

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

---

## The options, in plain words

Open **Options → Plugins → Everything**. The settings are:

| Setting | What it does |
|---------|--------------|
| **Maximum results** | How many file results this plugin may add to the list (0 turns the plugin off without removing it). |
| **Minimum query length** | How many letters you must type before it asks Everything. |
| **Everything sort order** | Name / newest first / most-used first. Launchy still re-ranks the merged list, so this only breaks ties between equally good matches. |
| **Result weight** | Higher values push file results above other Launchy results. Leave at 0 for normal behaviour. |
| **Match the path, not just the file name** | Match your query against the full folder path, not only the file name. |
| **Include folders** | Also show folders that match. |
| **Search after Tab as well** | Normally the text after a Tab is an argument for the command before it; tick this to send it to Everything too. |
| **Everything64.dll** | The path to the SDK DLL. Leave empty to auto-detect, or browse to the file. |

---

## If it is not working

The status line on the Everything options page is your first clue. Here is how to read
it.

| Status you see | What it means | What to do |
|----------------|---------------|------------|
| `Everything64.dll not found ...` | Launchy cannot locate the SDK DLL. | Re-check step 2–3: did you download the SDK and place `Everything64.dll` next to `Everything.exe` (or browse to it in the options)? |
| `DLL: ... (version)` but `Everything: not reachable - ...` | The DLL is loaded, but Launchy cannot talk to Everything. | Make sure the Everything program is actually running (tray icon present). If it is running and still unreachable, one of you may be running as administrator while the other is not — run both at the same level. |
| Everything is running, but no file results appear | The plugin is loaded but something in the settings is filtering everything out. | Check **Minimum query length** (type more letters) and **Maximum results** (not 0). Remember short queries are deliberately skipped. |

---

## Troubleshooting quick list

* **Everything is not running** — the plugin only adds results while Everything is
  alive in the background. Start it, and set it to launch at login.
* **Running as administrator** — if Launchy runs elevated but Everything does not (or
  the other way around), Windows blocks the connection between them. Run both elevated,
  or both normally.
* **The SDK DLL is the wrong one** — `Everything64.dll` is the 64-bit one. A 32-bit
  `Everything32.dll` will not do on a 64-bit Launchy.
* **After changing the DLL path, click OK** — the plugin reloads the DLL when you apply
  the options.
