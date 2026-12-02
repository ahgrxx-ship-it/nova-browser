# Shared ownership

See AGENTS.md for central routes, branch and cleanup rules.

| Agent | Responsibility |
|---|---|
| Codex | integration, architecture, build, distribution, centralization, cleanup |
| Verde | product, Horizon, interface |
| Phantom | CPU/GPU/memory, Feather, GameSense |
| Fortress | CEF, SQLite, compatibility, security |
| Sentinel | regression suites and reproducible defects |
| Spectre | authorized Rust modules and Shield |
| OpenCode | scoped experiments with measured consumers |

Existing agent checkouts remain in place until their owners publish and finish.
New worktrees belong under `<Desktop>/NORT/worktrees`. Shared files need reviewed
patches rather than simultaneous editing. No agent may push main or force push.
