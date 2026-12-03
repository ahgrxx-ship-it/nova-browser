# NORT Browser agent guide

## OVERSEER active-session coordination

- Active integration branch: `mission-068/atlas-nemesis`; keep `main` untouched.
  REBIRTH `a1aabda` remains the last promoted build until new gates pass.
- Codex primarily reviews, dispatches concrete follow-up tasks through existing
  agent chats, integrates and compiles. A finished report is REVIEW, not success.
- Use `tools/overseer/overseer.py` on demand. Private session/task evidence lives
  at `<Desktop>/nort/reports/overseer`; sanitized checkpoints are `OVERSEER-*.md`.
  Record actual observations; a reservation or new commit never proves execution.
- Respect the exclusive build/benchmark lease. Expiry is not permission to start
  a competing job; verify completion before explicitly releasing it.
- Temporary provider failures wait at least three minutes with backoff; explicit
  quota exhaustion is not retried until renewed. No paid model/account changes.
- `pause` stops new assignments/leases. No resident service, Windows autostart or
  claim of supervision after the active Codex session has ended.

## REBIRTH shared workspace

- Official development checkout: `<Desktop>/NORT/source` (Windows may display
  the pre-existing directory as `nort`). Existing unrelated files in its parent
  are preserved. Browser source is `spikes/cef-shell`; never create a second browser.
- Integration branch: `mission-058/project-rebirth`, pending validation/review.
  Main is protected by policy: no pushes, merges or force pushes to main.
- Each agent uses an independent branch and `git worktree add` under
  `<Desktop>/NORT/worktrees/<agent>`. Never share mutable build output.
- Codex owns integration/distribution/cleanup; Verde owns product/UI; Phantom
  performance/Feather; Fortress backend/CEF/storage; Sentinel QA; Spectre Shield
  and authorized Rust modules. Coordinate shared FFI, TabManager and shell files.
- Use `BUILD.md` for installed tools and the pinned dependency. Do not duplicate
  CEF downloads. Keep profile data outside source/build trees.
- Before push check `git branch --show-current` and use an explicit remote ref:
  `git push origin HEAD:refs/heads/<authorized-branch>`. Never push implicitly.
- Cleanup requires an exact-path inventory, unique-work recovery, no active
  consumer, no personal data, and a verified replacement. Unknown items stay.
  Inventory defaults to read-only; never delete from a name match alone.
- CPU targets are aspirations: measure the whole process tree with equivalent
  loaded pages; keep sandbox/TLS/isolation and user-work protections intact.
- Keep Liquid's obsidian/graphite/silver identity, vector icons and DPI scaling.
  Validate resize, focus, menu command IDs and shutdown before promotion.

- Build on the existing Rust scaffold and Mission 001 evidence. Use DEVELOPMENT_STATUS.md for current results. The private remote retains the name `ahgrxx-ship-it/nova-browser`.
- Keep changes on a branch and in reviewable commits. Preserve other work and the original Mission 001 report.
- For Rust changes, run `cargo fmt --check`, `cargo check --locked`, and `cargo test --locked`. Report checks as pending when a suitable environment is unavailable. Use CI when local tooling is missing. Ask before installing global software.
- Keep the native shell, Rust policy, and engine adapter separate. Treat CEF as a candidate under ADR-0001. Keep the prototype isolated and sandboxing and Site Isolation active.
- Keep credentials, personal browsing data, and local profiles out of Git and test artifacts. Use BENCHMARKS.md for repeatable measurements and SECURITY.md for security gates.
- Use the focused skills in `.agents/skills/` when the task matches their descriptions.

- Feather: pending restore metadata may have no CEF browser; never automatically discard a loaded page when user activity is unknown. Manual unload requires a per-tab warning and explicit one-shot consent, all known vetoes, and CloseBrowser(false); a beforeunload warning must cancel optimization. Keep process metrics distinct from per-tab attribution. Preserve semantic URL queries/fragments subject to the Rust persistence filter.
