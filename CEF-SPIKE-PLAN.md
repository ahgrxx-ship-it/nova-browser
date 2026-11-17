# NORT Windows one-tab prototype plan

The first Phase 1 milestone is a native Windows x64 window with an address bar and a single working CEF tab. This plan precedes the wider evaluation in ADR-0001 and AI_HANDOFF.md. CEF remains provisional.

## Dependencies

- Use a supported Windows x64 environment with the MSVC toolset, Windows SDK, and CMake required by the selected CEF package. Use a Rust MSVC-compatible target when linking the Rust static library.
- Pin a supported Windows x64 CEF binary distribution, including its upstream URL, digest, CEF/Chromium versions, build configuration, and bundled licenses. Follow the package's build instructions for the sample and the matching Windows sandbox artifacts.
- Use a fresh test profile outside the checkout and two controlled test origins, plus a small selection of public HTTPS pages without accounts. The binary distribution supplies Chromium for this milestone.

## Implementation order

1. Build and run the official CEF sample with its sandbox enabled. Record the exact commands and startup, navigation, and shutdown evidence. Stop integration if the environment cannot produce a sandboxed sample.
2. Create `spikes/cef-shell/` with a C++ CEF host and a native Win32 window for the first slice. Put a native address bar and one tab above the embedded content view. Keep window commands, focus, and resize in the shell. Use windowed hosting as the first experiment. Record the implications for the WinUI 3 and Win32 decision in ADR-0001.
3. Keep CEF initialization, subprocesses, navigation, callbacks, and shutdown in the host. Have Rust own one tab ID and navigation state through a narrow C ABI when wiring coordination. Define thread affinity and ownership of strings and handles. Dispatch UI changes on the owning thread and keep callbacks bounded. Review allowed top-level schemes and let CEF perform URL parsing and normal certificate validation.
4. Exercise the acceptance checks below. Record versions, outcomes, and evidence in `ENGINE-SPIKE.md`. Continue with wider compatibility, performance, and update gates before ADR-0002.

## Risks and acceptance

| Risk | Evidence required to accept the milestone |
| --- | --- |
| Bootstrap or incompatible dependencies | The official sample and NORT spike build from documented commands against pinned binaries in a supported environment. |
| Native hosting or thread ownership | One native window, one visible tab, and a keyboard-accessible address bar render and resize correctly. A typed HTTPS URL loads. Redirects update the address bar. Navigation failure leaves the shell responsive and shutdown releases engine processes. |
| Isolation or unsafe defaults | Verify the running renderer sandbox and Site Isolation with the controlled cross-site fixture. Record sandbox and process-isolation evidence for that build. Keep certificate errors enforced and defer unimplemented permissions and downloads with safe defaults. A failure blocks use beyond controlled testing. |
| FFI lifecycle | Verify ownership, thread routing, errors and shutdown with a fake host contract check and a CEF smoke run. |
| Misleading performance or stale CEF | Record startup and memory baselines under BENCHMARKS.md and identify the CEF security-update source and owner. Keep wider performance and update viability as Phase 1 gates. |

Primary references include [CEF branches and building](https://github.com/chromiumembedded/cef/blob/master/docs/branches_and_building.md), [CEF binary distributions](https://cef-builds.spotifycdn.com/index.html), and [ADR-0001](ARCHITECTURE.md).
