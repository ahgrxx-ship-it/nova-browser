# OVERSEER — local coordination, on demand

Standard-library Python CLI. It does **not** dispatch prompts, control apps,
launch workers/builds, access app databases, connect to the network or run as a
service. Dispatch and visual confirmation remain explicit Computer Use steps.
An assignment reserves work; it never marks an agent `WORKING`.

Default private state is `<Desktop>/nort/reports/overseer`, outside Git. Override
with `--state-dir` before the command. Repository-contained state and reparse
paths are rejected. Never put secrets, browsing data or credentials in evidence.

```text
python tools/overseer/overseer.py register Phantom --app Kilo --session "Agent 4 existing NORT conversation" --worktree worktrees/oblivion
python tools/overseer/overseer.py observe Phantom READY --evidence "Idle composer visually confirmed"
python tools/overseer/overseer.py task cpu-loop --priority P0 --claim spikes/cef-shell/src/message_loop.cpp --accept "Focused regression passes" --accept "Equivalent before/after measurement"
python tools/overseer/overseer.py assign cpu-loop Phantom
```

The optional session registry stores the app, existing conversation and portable
central-relative worktree, without accessing app internals. Registration is not
a runtime observation. Changed mappings invalidate the previous runtime state;
observations and error records preserve the mapping. Session names stay local.
For Cloud sessions, omit `--worktree`; the registry records `null`, never an
invented local path. Existing local mappings remain compatible.

Send the prompt through Computer Use, verify receipt, then record the **observed**
state with `observe Phantom WORKING --evidence "Visible tool execution"`.
READINESS observations expire after five minutes. Assignment refuses unresolved
dependencies, other active work for the same agent and overlapping file/directory
claims (case-insensitive, no globs). Use repeated `--depends`, `--claim`, `--accept`.

```text
python tools/overseer/overseer.py result cpu-loop pass --evidence "Local validation evidence reference"
python tools/overseer/overseer.py complete cpu-loop --accept-evidence "Regression log reference" --accept-evidence "Measurement reference"
python tools/overseer/overseer.py lease Phantom build --seconds 1800 --evidence "No other build or benchmark running"
python tools/overseer/overseer.py release Phantom --evidence "Owned build exited; machine available"
python tools/overseer/overseer.py error Verde quota --evidence "Explicit quota banner"
python tools/overseer/overseer.py error Fortress temporary --evidence "Recoverable connection error"
python tools/overseer/overseer.py pause
python tools/overseer/overseer.py resume
python tools/overseer/overseer.py status
```

Results move to `REVIEW`; only explicit passing review plus evidence for **each**
criterion can mark `DONE`. Claims remain reserved during review. Only one heavy
resource lease exists. Expiry is a warning, **not** permission to overlap a job;
its owner must explicitly release it after verifying the process finished.
Pause blocks new assignments and leases, not observations or recovery records.

Confirmed quota never triggers automatic retry. Temporary error delay starts at
three minutes, doubles to one hour, and still needs a new confirmed READY
observation after the delay. The tool performs no retries or app interactions.

`discover --repo <checkout>` runs only official local `git log --all` (100 latest
commits, no fetch). New hashes enter `REVIEW`, never completion. `export --repo
<checkout>` writes `OVERSEER-STATE.md`, `OVERSEER-TASKS.md` and
`OVERSEER-RESULTS.md`; free-text evidence, criteria, task paths and private paths
are omitted, with evidence hashes/counts retained. No-change scans do not grow
the journal.

All writes use a bounded exclusive lock. The append-only, fsynced journal is
authoritative; the JSON cache is replaced atomically. A crash before cache
replacement recovers from the journal. Incomplete journal tails, invalid schema,
missing journals and an existing writer lock fail closed. Never remove a lock
without checking its recorded PID is no longer writing. Preserve all files for
manual recovery; no automatic stale-lock deletion or journal truncation exists.
Limits: 500 agents/tasks/commit hashes each, 100 claims/dependencies/criteria per
task, 16 MiB journal. At the cap, stop and perform a reviewed state migration;
do not simply delete or rotate the authoritative journal.

Tests: `python -m unittest discover -s tools/overseer -p test_overseer.py`.
