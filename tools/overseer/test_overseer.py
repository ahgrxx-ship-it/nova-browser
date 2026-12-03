"""Safety gates and crash-recovery tests; no agents/network/builds involved."""
from datetime import datetime, timedelta, timezone
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import overseer as o

NOW = datetime(2026, 12, 3, 5, 0, tzinfo=timezone.utc)


class CoordinationTests(unittest.TestCase):
    def setUp(self):
        self.s = o.empty()
        o.observe(self.s, "Phantom", "READY", "Visible idle composer", NOW)
        o.observe(self.s, "Fortress", "READY", "Visible idle composer", NOW)

    def task(self, name="cpu", deps=None, claims=None):
        o.add_task(self.s, name, "P0", deps or [], claims or ["src/engine.cpp"], ["Test passes", "Measured"])

    def test_registered_conversation_survives_observations_and_errors(self):
        o.register(self.s, "Phantom", "Kilo", "Agent 4 existing NORT", "worktrees/oblivion", NOW)
        self.assertEqual(self.s["agents"]["Phantom"]["state"], "OFFLINE")
        mapping = self.s["agents"]["Phantom"]["session"].copy()
        o.observe(self.s, "Phantom", "WORKING", "Tool execution visually confirmed", NOW)
        self.assertEqual(self.s["agents"]["Phantom"]["session"], mapping)
        o.record_error(self.s, "Phantom", "temporary", "Connection failed", NOW)
        self.assertEqual(self.s["agents"]["Phantom"]["session"], mapping)
        o.validate(self.s)

    def test_changed_session_mapping_invalidates_runtime_observation(self):
        o.register(self.s, "Phantom", "Kilo", "Agent 4", "worktrees/oblivion", NOW)
        o.observe(self.s, "Phantom", "WORKING", "Tool execution", NOW)
        o.register(self.s, "Phantom", "Kilo", "Agent 4", "worktrees/oblivion", NOW)
        self.assertEqual(self.s["agents"]["Phantom"]["state"], "WORKING")
        o.register(self.s, "Phantom", "Kilo", "Different session", "worktrees/oblivion", NOW)
        self.assertEqual(self.s["agents"]["Phantom"]["state"], "OFFLINE")
        with self.assertRaises(ValueError):
            o.register(self.s, "Other", "Kilo", "Agent", "C:/Users/Example", NOW)

    def test_cloud_session_has_no_invented_local_worktree(self):
        o.register(self.s, "Verde", "Freebuff", "Existing NORT Cloud", None, NOW)
        self.assertIsNone(self.s["agents"]["Verde"]["session"]["worktree"])
        o.observe(self.s, "Verde", "WORKING", "Cloud tool execution visible", NOW)
        o.validate(self.s)
        self.assertIsNone(self.s["agents"]["Verde"]["session"]["worktree"])

    def test_assignment_reserves_without_inventing_working(self):
        self.task()
        o.assign(self.s, "cpu", "Phantom", NOW)
        self.assertEqual(self.s["tasks"]["cpu"]["status"], "ASSIGNED")
        self.assertEqual(self.s["agents"]["Phantom"]["state"], "READY")
        o.validate(self.s)

    def test_dependency_must_be_done_and_owner_must_be_fresh_ready(self):
        self.task(deps=["base"])
        with self.assertRaises(ValueError):
            o.assign(self.s, "cpu", "Phantom", NOW)
        self.s["tasks"]["cpu"]["dependencies"] = []
        with self.assertRaises(ValueError):
            o.assign(self.s, "cpu", "Phantom", NOW + timedelta(seconds=301))
        o.observe(self.s, "Phantom", "WORKING", "Visible tool use", NOW)
        with self.assertRaises(ValueError):
            o.assign(self.s, "cpu", "Phantom", NOW)

    def test_directory_file_conflicts_casefold_and_agent_reservation(self):
        self.task(claims=["SRC/Engine"])
        o.assign(self.s, "cpu", "Phantom", NOW)
        self.task("second", claims=["src/engine/main.cpp"])
        with self.assertRaises(ValueError):
            o.assign(self.s, "second", "Fortress", NOW)
        self.s["tasks"]["second"]["claims"] = ["other.cpp"]
        with self.assertRaises(ValueError):
            o.assign(self.s, "second", "Phantom", NOW)
        o.assign(self.s, "second", "Fortress", NOW)

    def test_claims_reject_absolute_parent_and_glob_paths(self):
        for path in ("../source", "C:/Users/person", "/etc", "src//x", "src/*", "src|x"):
            with self.assertRaises(ValueError, msg=path):
                o.claim(path)

    def test_result_is_not_completion_and_acceptance_is_explicit(self):
        self.task()
        o.assign(self.s, "cpu", "Phantom", NOW)
        o.result(self.s, "cpu", "pass", "Unit test evidence", NOW)
        self.assertEqual(self.s["tasks"]["cpu"]["status"], "REVIEW")
        with self.assertRaises(ValueError):
            o.complete(self.s, "cpu", ["Only one of two criteria"])
        o.complete(self.s, "cpu", ["Unit test log", "Before/after measurement"])
        self.assertEqual(self.s["tasks"]["cpu"]["status"], "DONE")

    def test_pause_blocks_assignment_and_heavy_lease(self):
        self.task()
        self.s["paused"] = True
        with self.assertRaises(ValueError):
            o.assign(self.s, "cpu", "Phantom", NOW)
        with self.assertRaises(ValueError):
            o.lease(self.s, "Phantom", "build", 60, "No other build", NOW)

    def test_confirmed_quota_never_auto_retries(self):
        self.task()
        o.record_error(self.s, "Phantom", "quota", "Explicit quota banner", NOW)
        self.assertIsNone(self.s["agents"]["Phantom"]["retry"]["after"])
        with self.assertRaises(ValueError):
            o.assign(self.s, "cpu", "Phantom", NOW + timedelta(days=1))
        o.observe(self.s, "Phantom", "READY", "Quota recovered; composer visible", NOW)
        o.assign(self.s, "cpu", "Phantom", NOW)

    def test_transient_backoff_is_at_least_three_minutes_and_exponential(self):
        o.record_error(self.s, "Phantom", "temporary", "Temporary connection error", NOW)
        retry = self.s["agents"]["Phantom"]["retry"]
        self.assertEqual((o.parsed(retry["after"]) - NOW).total_seconds(), 180)
        o.observe(self.s, "Phantom", "READY", "Composer available", NOW + timedelta(seconds=1))
        self.task()
        with self.assertRaises(ValueError):
            o.assign(self.s, "cpu", "Phantom", NOW + timedelta(seconds=2))
        o.record_error(self.s, "Phantom", "temporary", "Still unavailable", NOW + timedelta(seconds=180))
        retry = self.s["agents"]["Phantom"]["retry"]
        self.assertEqual((o.parsed(retry["after"]) - NOW).total_seconds(), 540)

    def test_expired_lease_is_not_permission_to_overlap_a_live_job(self):
        o.lease(self.s, "Phantom", "build", 30, "Build reserved", NOW)
        with self.assertRaises(ValueError):
            o.lease(self.s, "Fortress", "benchmark", 30, "Next benchmark", NOW + timedelta(seconds=60))
        with self.assertRaises(ValueError):
            o.release(self.s, "Fortress", "Wrong owner")
        o.release(self.s, "Phantom", "Build process exited")
        o.lease(self.s, "Fortress", "benchmark", 30, "Machine idle", NOW)

    def test_unknown_schema_or_invalid_observation_fails_closed(self):
        self.s["schema"] = 2
        with self.assertRaises(ValueError):
            o.validate(self.s)
        with self.assertRaises(ValueError):
            o.observe(o.empty(), "agent", "READY", "", NOW)


class PersistenceTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.store = o.Store(self.root / "private")

    def mutate(self):
        return self.store.change("observe", "Phantom", lambda s: o.observe(s, "Phantom", "READY", "PRIVATE C:/Users/Example token=synthetic-secret", NOW), NOW)

    def test_append_only_sequence_and_atomic_cache(self):
        self.mutate()
        first = (self.store.path / "events.jsonl").read_bytes()
        self.store.change("pause", "control", lambda s: s.update(paused=True), NOW)
        self.assertTrue((self.store.path / "events.jsonl").read_bytes().startswith(first))
        self.assertEqual(self.store.load()["seq"], 2)
        self.assertTrue(self.store.load()["paused"])

    def test_committed_journal_recovers_after_cache_write_failure(self):
        with patch.object(o, "atomic", side_effect=OSError("Simulated replacement failure")):
            with self.assertRaises(OSError):
                self.mutate()
        recovered = self.store.load()
        self.assertEqual(recovered["agents"]["Phantom"]["state"], "READY")
        self.assertFalse((self.store.path / "write.lock").exists())

    def test_partial_tail_and_invalid_state_are_never_overwritten(self):
        self.mutate()
        journal = self.store.path / "events.jsonl"
        with journal.open("ab") as stream:
            stream.write(b'{"partial":')
        original = journal.read_bytes()
        with self.assertRaises(ValueError):
            self.mutate()
        self.assertEqual(journal.read_bytes(), original)

    def test_lock_timeout_preserves_other_lock(self):
        lock = self.store.path / "write.lock"
        lock.write_text("other owner", encoding="utf-8")
        with self.assertRaises(TimeoutError):
            with self.store.lock(timeout=.01):
                self.fail("Must not enter locked section")
        self.assertEqual(lock.read_text(encoding="utf-8"), "other owner")

    def test_state_directory_inside_repo_is_rejected(self):
        repo = self.root / "repo"
        repo.mkdir()
        (repo / ".git").write_text("gitdir: harmless-fixture")
        with self.assertRaises(ValueError):
            o.Store(repo / "private-state")

    def test_export_omits_private_evidence_and_has_portable_claim_counts(self):
        self.mutate()
        self.store.change("task", "cpu", lambda s: o.add_task(s, "cpu", "P0", [], ["src/engine.cpp"], ["PRIVATE acceptance"]), NOW)
        destination = self.root / "repo"
        destination.mkdir()
        o.export(self.store, destination)
        text = "\n".join(p.read_text(encoding="utf-8") for p in destination.glob("OVERSEER-*.md"))
        for secret in ("PRIVATE", "Example", "synthetic-secret", "C:/Users", "PRIVATE acceptance"):
            self.assertNotIn(secret, text)
        self.assertIn("READY", text)
        self.assertIn("Evidence SHA256 prefix", text)

    def test_export_rejects_reparse_or_symlink_target(self):
        destination = self.root / "export-target"
        destination.mkdir()
        link = self.root / "export-link"
        try:
            link.symlink_to(destination, target_is_directory=True)
        except OSError:
            self.skipTest("Creating a synthetic directory symlink is not permitted")
        try:
            with self.assertRaises(ValueError):
                o.export(self.store, link)
            self.assertFalse(list(destination.iterdir()))
        finally:
            link.unlink()


if __name__ == "__main__":
    unittest.main()
