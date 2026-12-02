# NORT Browser agent guide

- Build on the existing Rust scaffold and Mission 001 evidence. Use DEVELOPMENT_STATUS.md for current results. The private remote retains the name `ahgrxx-ship-it/nova-browser`.
- Keep changes on a branch and in reviewable commits. Preserve other work and the original Mission 001 report.
- For Rust changes, run `cargo fmt --check`, `cargo check --locked`, and `cargo test --locked`. Report checks as pending when a suitable environment is unavailable. Use CI when local tooling is missing. Ask before installing global software.
- Keep the native shell, Rust policy, and engine adapter separate. Treat CEF as a candidate under ADR-0001. Keep the prototype isolated and sandboxing and Site Isolation active.
- Keep credentials, personal browsing data, and local profiles out of Git and test artifacts. Use BENCHMARKS.md for repeatable measurements and SECURITY.md for security gates.
- Use the focused skills in `.agents/skills/` when the task matches their descriptions.

- Feather: pending restore metadata may have no CEF browser; never automatically discard a loaded page when user activity is unknown. Manual unload requires a per-tab warning and explicit one-shot consent, all known vetoes, and CloseBrowser(false); a beforeunload warning must cancel optimization. Keep process metrics distinct from per-tab attribution. Preserve semantic URL queries/fragments subject to the Rust persistence filter.
