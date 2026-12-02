# Integration provenance

| Source | Result |
|---|---|
| M051 82238b1 | known Windows baseline and recovery delivery |
| Unity 518af0b | inspected extension folders, normalized permission keys, groups |
| Limitless 8352ca8 | indexed hosts; backfill memory corrected in 042839d |
| Precision eadb617 / Sapphire 47c02fd | tokens and geometry, benchmark change excluded |
| Obsidian 0d4502d | whole menu rejected: IDs 10–13 collide with Horizon actions |
| Fortress 291dac9 | integrity/corruption tests awaiting selective review |
| Spectre | absent published engine; Shield not claimed operational |

No mass merge of historical agent branches. Original implementations and refs
remain recoverable. Existing profile schema v10 requires its new binary; old
binaries reject newer schemas, so never use personal profiles for downgrade tests.
