# Recovery checkpoint

Eleven original Git checkouts have verified `git bundle --all` backups in
`<Desktop>/NORT/reports/recovery-20261202`. Bundles include local refs and stashes;
binary tracked diffs are saved separately. Atlas untracked Sentinel/fixture
tests were copied as local recovery evidence. SHA256 was computed for bundles.

Original trees are untouched. These local backups are not a claim that every
dirty file has been secret-audited and published. No such directory may yet be
removed. Central source is an independent clone without hardlinked objects,
with official private GitHub origin; it does not depend on another worktree's
gitdir. Remote branches remain intact. Publish only audited source checkpoints.
