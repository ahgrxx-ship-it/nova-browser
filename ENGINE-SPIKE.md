# Mission 003 engine spike

## Pin and environment

The catalog listed CEF 156.0.30 (commit 6028375, Chromium 156.0.8078.96) as
stable for Windows x64 on 17 November 2026. Its matching minimal package
provides the wrapper source, libraries, bootstrap and runtime resources.
The build script pins the archive by SHA-256. Recheck the upstream stable
index and Chromium security releases before using this pin for another run.

The test machine ran Windows 11 x64 build 26200. The official prebuilt
`cefclient` archive matched the published SHA-1 digest, and its
`chrome://sandbox/` page displayed Renderer job and token lockdown with
Untrusted integrity. The network service was reported as Not Sandboxed
with this upstream build. GPU lockdown was Limited. The same sample loaded
Example Domain over HTTPS and rendered both sides of a controlled fixture.
The frame tree reported a locked top-level renderer for `127.0.0.1` and a
different locked out-of-process iframe renderer for `localhost`.
The local environment lacks MSVC, the Windows SDK and CMake. The private
GitHub Windows job builds the NORT DLL against the pinned release without
building Chromium.

## NORT prototype

See [build and test instructions](spikes/cef-shell/README.md). The prototype
uses the upstream sandbox bootstrap and rejects startup without sandbox data.
The native shell sends commands to the CEF adapter. The adapter uses the
existing Rust input policy and handles URL interpretation and engine callbacks.
Site Isolation is requested programmatically.

### Windows validation

The [Windows job](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/44040235538/job/133892749516)
compiled and packaged commit `88a05fe`. The downloaded ZIP matched the
SHA-256 printed in the job. The following tests ran on the extracted NORT
artifact in Windows 11 x64 build 26200:

| Check | Observed result |
| --- | --- |
| Startup and HTTPS | The native window opened and rendered Example Domain from `https://example.com/`. |
| Toolbar | Enter from the address bar loaded the local fixture. Back restored Example Domain, Forward restored the fixture, and Reload sent new requests for the parent and iframe. |
| Renderer sandbox | `chrome://sandbox/` recorded Lockdown with Untrusted integrity for the renderers. Windows token queries also returned restricted tokens with integrity RID 0. |
| Site Isolation | A page served at `127.0.0.1` embedded a frame served at `localhost` on the same loopback server. After navigating to `chrome://process-internals/#web-contents`, the back-forward cached tree showed the parent and its OOPIF in distinct renderer process IDs (6 and 15) locked to their respective sites. |
| Shutdown | Closing the window ended every NORT process. The temporary profile directory remained, so cleanup is pending. |
| Rust | Formatting, compilation and all 21 foundation unit tests passed. The Rust static library also built for the Windows MSVC ABI. |

The network service reports Not Sandboxed in both the upstream sample and
NORT. Treat the build as an experiment for test pages. Investigate network
service isolation, profile cleanup, and a reproducible security/update
baseline before moving beyond the spike.

- [CEF build catalog](https://cef-builds.spotifycdn.com/index.html)
- [CEF branches and compatibility](https://github.com/chromiumembedded/cef/blob/6028375/docs/branches_and_building.md)
- [Windows sandbox setup](https://chromiumembedded.github.io/cef/sandbox_setup)

## Mission 004 changes

The Windows host now creates its profile atomically under a retained temporary
directory handle. Cleanup compares the original directory identity, opens
entries relative to verified directory handles without following reparse
points, and preflights the tree before deleting. Profiles with reparse
points or unexpected hard links are retained. Only sharing and lock
violations get three retries. A persistent failure leaves the root and emits
the operation and Win32 error to a per-session diagnostic beside the profile,
with debugger and stderr fallback. CEF file logging is disabled for the
spike so its process-lifetime logger cannot hold a file inside the profile.
The original Mission 003 cleanup error was not captured.

In Chromium 156.0.8078.96, the network sandbox feature defaults to disabled
and the implementation limits Windows support to Windows 10 build 19041 or
later on supported architectures. The CEF client requests
`NetworkServiceSandbox` using its browser-process command-line callback
while retaining Site Isolation and external argument filtering. A switch
does not establish isolation. Verify the utility process in
`chrome://sandbox/`, public HTTPS navigation, and the renderer sandbox
against the exact built artifact.

The Windows job runs a profile regression test (junction, replaced directory,
second session, and persistent sharing violation) and two browser cycles
with HTTPS navigation, normal shutdown and no residual process or profile.
Local Windows Rust formatting, compilation and all 21 foundation tests passed.

- [Pinned Chromium network sandbox feature](https://github.com/chromium/chromium/blob/156.0.8078.96/sandbox/policy/features.cc)
- [CEF command-line callback at the pinned revision](https://github.com/chromiumembedded/cef/blob/6028375/include/cef_app.h)

### First Windows run

The [Windows CTest run](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/44097217127/job/134087415390)
passed the filesystem cases. The first browser cycle reached HTTPS and
exited but logged Win32 error 32 (sharing violation) even after all in-process
retries. The cleaner now inherits only the parent directory, profile identity
and exact browser-process handles. It waits for process exit before retrying,
uses the same tree checks, and records a diagnostic if cleanup still fails.

On Windows 11 x64, the official CEF client accepted the feature flag and
listed `NetworkServiceSandbox` as enabled. Its actual network utility still
reported `Not Sandboxed` and launched with sandbox type `none`. Chromium's
network context manager checks platform support and policy and can fall back
following a failed launch. The reason for the result here is unconfirmed.

### Verified result

[Windows CI](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/44099168056)
passed the profile regression cases and two consecutive HTTPS startup/shutdown
cycles on code commit `5f4b1c4`. Both cycles ended with zero NORT browser
processes and zero residual profiles or diagnostics. [Rust CI](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/44099167903)
also passed. The artifact digest matched the Windows job.

On Windows 11 x64 build 26200, the same NORT package showed the live
Network Service as `Network` in `chrome://sandbox/`. The process command
line reported `--service-sandbox-type=network` and Windows
`TokenIsAppContainer` returned true. The network row showed legacy
Lockdown as None, while AppContainer isolation was present. Renderer tokens
remained restricted at integrity RID 0. The cross-site fixture again
showed the parent and iframe in separate site-locked processes (16 and 20).

Example Domain loaded over HTTPS. Back restored that document, Forward
restored the diagnostic page, and Reload sent new requests for both
fixture frames. Local closure left no NORT or cleaner process and no
profile in the test root. A startup with a regular file as the temporary
location exited with code 1 and preserved the fixture.

The official client comparison still showed an unsandboxed network
service with the feature flag. This does not negate the NORT result with
the packaged bootstrap and upstream ACL applied. The exact cause of the
difference and results on other hosts are unverified. Before broader
testing, reproduce the launch on a second clean Windows host with the
same package ACL, then capture launch diagnostics if the service falls
back to sandbox type `none`.
