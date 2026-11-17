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
Site Isolation is requested programmatically. Build results and any runtime
evidence for the NORT binary must be checked independently of the sample.

- [CEF build catalog](https://cef-builds.spotifycdn.com/index.html)
- [CEF branches and compatibility](https://github.com/chromiumembedded/cef/blob/6028375/docs/branches_and_building.md)
- [Windows sandbox setup](https://chromiumembedded.github.io/cef/sandbox_setup)
