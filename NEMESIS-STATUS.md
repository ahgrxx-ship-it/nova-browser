# ATLAS NEMESIS — M0068

Branch `mission-068/atlas-nemesis`, based on REBIRTH `a1aabda`.
Integration worktree: `<Desktop>/nort/worktrees/atlas-nemesis`.
Candidate: `<Desktop>/nort/build/nemesis-candidate`; never overwrite REBIRTH.

- M0064/Phantom and M0065/Fortress delivered through their existing Kilo chats,
  Code mode. M0066 plus the full Overdrive expansion delivered to existing
  OpenCode/MiMo chat. Freebuff explicitly exhausted its hours; no retries/payment.
- Reviewed OBLIVION `b97bde1`: integrated keyboard ancestor-test consolidation.
  This is not evidence of lower multimedia CPU.
- Rejected Phantom `e12d204`: snapshot counter never advances after its first
  sample and its alternate probe does not isolate NORT's own storage. Author
  corrected/reverted it in `d166f87`; no defective cache enters this branch.
- Rejected Fortress `eba1aa7` as a playback benchmark: launcher never supplied
  the served video URL, playback was unconfirmed, and GPU-process presence
  does not demonstrate hardware decoding. Author received concrete corrections.
- Fixed GCC-warning-prone test fixtures without suppressing warnings. Added
  privacy-safe Connected timeout diagnostics without retries/longer timeouts.
- Reproduced REBIRTH Connected failure locally: closing a tab invalidates the
  strip (cycle1, close-tab). Testing Chrome's mandatory-close handling separately
  from Alloy's DoClose; full window shutdown must remain sequential/cancelable.
- Reusing the opt-in CPU probe: retained identities/final CPU, bounded sampling,
  interval mean/max/P95/P99. Nine accounting tests passed, including an observed
  Windows child that exits. Entirely unobserved short-lived children remain a
  documented limitation. No production observer/timer was added.
- Fixing exact-host asynchronous site permission reads: the newest2048-row panel
  list cannot be the authority for older stored blocks. No UI-thread SQLite.
- Current Actions failures before runner startup are account billing/spending
  restrictions. No account/billing changes, no disabled tests, no green claim.

Next gate: finish candidate build, CTest/Rust, Connected and Alloy smoke with
isolated profiles; only then measure comparable workloads and consider package
promotion. No CPU reduction or completed multimedia objective claimed yet.
