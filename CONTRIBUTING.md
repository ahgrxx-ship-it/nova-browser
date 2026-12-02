# Contributing to the private NORT integration

Read AGENTS.md, CURRENT-STATUS.md and BUILD.md. Start from the approved integrated
checkpoint, create an independent branch/worktree, and preserve local changes.
Submit small reviewed patches with provenance and actual validation. Never merge
main or push it automatically. Check the branch and spell the remote destination
explicitly. Do not copy entire older agent branches over current consumers.

Coordinate FFI and shared headers before edits. Keep process-local tool settings,
bounded storage/queues, sandbox/TLS/profile isolation, and measurable performance.
Use synthetic profiles; no secrets, browsing data or raw local inventories in Git.
Compile Windows CEF and run relevant regression tests before claiming usability.
Only the local integrator promotes the packaged desktop shortcut or retires builds.
