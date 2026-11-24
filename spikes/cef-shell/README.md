# NORT CEF prototype

The native tab strip provides a separate CEF browser view and history for
each tab. Startup and new tabs open the built-in NORT Home. Its HTML and CSS
are packaged in the executable, and its search form sends a standard HTTPS
query to DuckDuckGo, the default provider. Quick links are ordinary web links.
NORT Home has no scripts or privileged native interface.
Use + or Ctrl+T to open a tab, Ctrl+W to close it, and Ctrl+Tab or
Ctrl+Shift+Tab to cycle. Click a tab to select it or use its close icon. Closing the last tab
closes NORT. Inactive views stay live and retain their page state. Tabs in the same run share the selected persistent CEF profile. The temporary-engine fixture uses the original exclusive profile and cleaner.

The Win32 shell calls the CEF adapter through
`BrowserCommands`. The adapter calls the Rust navigation policy through a
synchronous C ABI and leaves URL parsing and rendering to CEF.

## Favorites and history

Use the star to save or remove the active web page. The adjacent library
button opens Favorites or History. Use an entry's submenu to open or remove
it. History can also be cleared with a confirmation. The native Windows
menu uses the system menu appearance.

The Rust bridge owns one bundled SQLite connection on a worker thread.
It uses a bounded command channel, parameterized writes, versioned
transactions and 12-entry pages ordered by insertion ID. The initial
schema is version 1. Newer unsupported schemas are left intact. Win32 and
CEF send copied arguments and receive bounded result pages through the
browser-process ABI. No web APIs expose the database.

Windows resolves LocalAppData and stores `NORT Browser/browser.sqlite3`
there. The temporary CEF profile and its cleaner do not use this path.
The smoke test overrides the data root through `NORT_TEST_STORAGE_ROOT`
in its isolated process, outside the temporary profile directory. Neither
the database nor Chromium data belongs in Git artifacts.

History records completed public HTTP(S) GET documents. Internal pages,
failed loads and same-document navigation are excluded. URLs with userinfo
are rejected. The query and fragment are discarded, and for these visits
the sanitized URL also stands in for the page title. Routes that depend on
these components may reopen differently. Cookie and form stores remain
owned by CEF. There is no history sync or telemetry.

## Session restoration

Schema 2 adds transactional current and previous session snapshots and a
startup preference to the same database. Snapshots preserve up to 64 tab
URLs, their order and the active index. Unchanged snapshots skip writes.
The storage thread handles migration, reads and writes. Startup saves the
previous snapshot before replacing the current one. A process failure
recovers the last completed transaction.

The library menu offers Restore tabs at startup and Restore previous
session. Uncheck startup restoration to open NORT Home. Manual restoration
requires a single NORT Home tab and can run once per launch. Startup
restoration yields to navigation the user already started. The current
implementation loads all restored CEF views. Form values, cookies, scroll
positions and per-tab back stacks are not part of URL restoration.

The same URL sanitization as history applies. A blank stored URL denotes
NORT Home. Other internal pages reopen as NORT Home. Snapshots with invalid
URLs, more than 64 tabs or an invalid active index are rejected by Rust.

## Build and run on Windows x64

Use PowerShell 7, CMake, Visual Studio 2022 with the C++ desktop workload and
Windows SDK, and Rust with target `x86_64-pc-windows-msvc`. From the repository
root, choose an output location outside the checkout and run:

```powershell
rustup target add x86_64-pc-windows-msvc
./spikes/cef-shell/build.ps1 -BuildRoot "$env:TEMP/nort-cef-build"
& "$env:TEMP/nort-cef-build/build/package/NORT.exe"
```

The build checks the CEF archive digest and uses the official bootstrap to load
`NORT.dll` with sandbox information. Packaging replaces the icon group in
the packaged copy of the bootstrap with NORT Slate's compass at 16, 24, 32, 48,
and 256 px. Win32 uses that same resource for the window class. NORT Home embeds
the local SVG artwork. The build fails if configured without
the sandbox. The application refuses missing sandbox information, disables
external Chromium switches, requests Site Isolation, and keeps the test
profile outside the checkout. It packages the CEF notices alongside the DLLs.

The private Windows job generates NORT-Setup-x64.exe and NORT-Portable-x64.zip. Extract the complete portable package into its own folder and open NORT.exe. NORT prepares sandbox read/execute access on program resources. The installer uses a per-user program folder. Both editions keep personal data outside the program directory.

Use test pages without accounts. The prototype blocks pop-ups, explicit
downloads and main-frame schemes outside HTTP(S) and two diagnostic pages.
Distribution is unsigned. Remote updates and a product security review are pending.

## Manual validation

1. Open the application and confirm NORT Home renders. Try a search and a quick link. Enter a second
   HTTPS URL and confirm Back, Forward and Reload. Open two additional tabs,
   switch by click and keyboard, and check each URL and title after switching.
2. Open `chrome://sandbox/` and confirm renderer restrictions. For Site
   Isolation, open `chrome://process-internals/` and check the mode and
   renderer identifiers for a controlled cross-site iframe. A switch alone is
   insufficient evidence. The official `cefclient` can keep a diagnostic tab
   open beside the fixture.
3. Close one tab with Ctrl+W, then close the window with several tabs open and verify that its child processes exit. Permanent profiles retain synthetic favorites, cookies and localStorage on restart. In temporary-engine mode verify removal of the owned temporary profile. Record the
   result, any failures, and the exact Windows and CEF versions in
   [ENGINE-SPIKE.md](../../ENGINE-SPIKE.md).

Upstream references include [binary builds](https://cef-builds.spotifycdn.com/index.html)
and [Windows sandbox setup](https://chromiumembedded.github.io/cef/sandbox_setup).
