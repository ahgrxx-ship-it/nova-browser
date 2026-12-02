# NORT Browser agent guide

## Shared integration base — ATLAS

Build paths and verified commands are in `ATLAS-BUILD.md`.

- Start new integration work from `origin/mission-028/atlas`; record the exact
  validated SHA in the mission status. Existing branches retain their history
  and submit reviewed changes to ATLAS. Do not reset another developer's checkout.
- ATLAS owns integration and the definitive `NORT Browser.lnk`. Phantom owns
  performance, Fortress security/stability, Eclipse visual design and Horizon
  navigation features. Coordinate shared headers before changing contracts.
- Native UI actions use `BrowserCommands::ExecutePageCommand` and the append-only
  `nort::atlas::PageCommand` enum in `spikes/cef-shell/src/page_commands.h`.
  The CEF adapter selects the active browser; UI controls never own CEF pointers.
  Calls run on the CEF UI thread and return false for unavailable capabilities.
- `FindInPage` in `cef_page_commands.h` accepts explicit bounded search text.
  Zoom uses official `CanZoom`/`Zoom`, preserving Chromium limits and policy.
  Keep these native contracts inaccessible to external pages. Rust feature
  models require an adapter and persistence tests before being marked integrated.

- Build on the existing Rust scaffold and Mission 001 evidence. Use DEVELOPMENT_STATUS.md for current results. The private remote retains the name `ahgrxx-ship-it/nova-browser`.
- Keep changes on a branch and in reviewable commits. Preserve other work and the original Mission 001 report.
- For Rust changes, run `cargo fmt --check`, `cargo check --locked`, and `cargo test --locked`. Report checks as pending when a suitable environment is unavailable. Use CI when local tooling is missing. Ask before installing global software.
- Keep the native shell, Rust policy, and engine adapter separate. Treat CEF as a candidate under ADR-0001. Keep the prototype isolated and sandboxing and Site Isolation active.
- Keep credentials, personal browsing data, and local profiles out of Git and test artifacts. Use BENCHMARKS.md for repeatable measurements and SECURITY.md for security gates.
- Use the focused skills in `.agents/skills/` when the task matches their descriptions.

- Feather: pending restore metadata may have no CEF browser; never automatically discard a loaded page when user activity is unknown. Manual unload requires a per-tab warning and explicit one-shot consent, all known vetoes, and CloseBrowser(false); a beforeunload warning must cancel optimization. Keep process metrics distinct from per-tab attribution. Preserve semantic URL queries/fragments subject to the Rust persistence filter.
