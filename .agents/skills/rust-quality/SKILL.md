---
name: rust-quality
description: Review or validate Rust changes in NORT, including navigation inputs, tab policy, unit tests, and boundary safety.
---

- Run the Rust checks defined in AGENTS.md. Reproduce a failing check on the baseline when its origin is unclear. Keep formatting fixes separate from behavior changes.
- For navigation, verify that control characters are rejected before trimming. Keep URL and scheme handling at the future engine adapter boundary. For suspension, verify user-work protections and the exclusions for active and restoring tabs.
- Keep policy deterministic and hardware-independent. If an FFI boundary is added, verify thread ownership, input lengths, handle lifetimes, and panic containment against ARCHITECTURE.md.
