"""Deterministic regression cases for opt-in process-tree accounting."""
import unittest
import os
import subprocess
import sys
import time
from cpu_tree_accounting import (CpuAccounting, child_within_parent_lifetime,
                                 summarize_intervals)


class CpuTreeAccountingTests(unittest.TestCase):
    def test_existing_process_counts_only_interval_and_includes_final_exit(self):
        ledger = CpuAccounting()
        ledger.observe((12, 100), 90)
        ledger.observe((12, 100), 91)
        ledger.observe((12, 100), 93)
        ledger.observe((12, 100), 93)
        self.assertEqual(ledger.total_seconds, 3)

    def test_new_process_lifetime_counted_even_if_gone_by_final_snapshot(self):
        ledger = CpuAccounting()
        ledger.observe((12, 100), 5)
        ledger.observe((13, 200), .25, include_lifetime=True)
        ledger.observe((13, 200), .75)
        self.assertEqual(ledger.total_seconds, .75)

    def test_reused_pid_has_separate_baseline(self):
        ledger = CpuAccounting()
        ledger.observe((12, 100), 10)
        ledger.observe((12, 100), 11)
        ledger.observe((12, 500), .5, include_lifetime=True)
        self.assertEqual(ledger.total_seconds, 1.5)

    def test_counter_regression_is_flagged_and_not_double_counted(self):
        ledger = CpuAccounting()
        ledger.observe((12, 100), 10)
        ledger.observe((12, 100), 11)
        ledger.observe((12, 100), 9)
        ledger.observe((12, 100), 12)
        self.assertEqual(ledger.total_seconds, 2)
        self.assertEqual(ledger.counter_regressions, 1)

    def test_parent_pid_reuse_cannot_attach_older_or_post_exit_process(self):
        self.assertTrue(child_within_parent_lifetime(150, 100, 200))
        self.assertTrue(child_within_parent_lifetime(150, 100, 0))
        self.assertFalse(child_within_parent_lifetime(50, 100, 0))
        self.assertFalse(child_within_parent_lifetime(250, 100, 200))

    def test_machine_normalization_and_time_weighted_mean(self):
        result = summarize_intervals([
            {"seconds": 1, "cpu_seconds": 1},
            {"seconds": 3, "cpu_seconds": 0},
        ], 4)
        self.assertEqual(result["cpu_machine_percent_mean"], 6.25)
        self.assertEqual(result["cpu_machine_percent_max_interval"], 25)
        self.assertEqual(result["cpu_machine_percent_p95_interval"], 25)

    def test_nearest_rank_p95_and_p99(self):
        result = summarize_intervals([
            {"seconds": 1, "cpu_seconds": i / 100} for i in range(1, 101)
        ], 1)
        self.assertEqual(result["cpu_machine_percent_p95_interval"], 95)
        self.assertEqual(result["cpu_machine_percent_p99_interval"], 99)

    def test_empty_and_invalid_inputs(self):
        self.assertIsNone(summarize_intervals([], 1)["cpu_machine_percent_mean"])
        with self.assertRaises(ValueError):
            summarize_intervals([], 0)
        with self.assertRaises(ValueError):
            summarize_intervals([{"seconds": 0, "cpu_seconds": 1}], 1)
        with self.assertRaises(ValueError):
            CpuAccounting().observe((1, 1), float("nan"))


@unittest.skipUnless(os.name == "nt", "Windows query-handle integration")
class WindowsRetainedProcessTests(unittest.TestCase):
    def test_observed_child_final_cpu_survives_exit(self):
        from cpu_tree_probe import ProcessTree
        tree = ProcessTree(os.getpid())
        child = None
        try:
            self.assertTrue(tree.add(os.getpid(), initial=True))
            tree.sample(initial=True)
            tree.start_wall_ticks = time.time_ns() // 100 + 116444736000000000
            child = subprocess.Popen([
                sys.executable, "-c",
                "import sys,time; print('ready',flush=True); sys.stdin.readline(); "
                "finish=time.process_time()+.15\n"
                "while time.process_time()<finish: pass\n",
            ], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
            self.assertEqual(child.stdout.readline().strip(), "ready")
            tree.sample()
            self.assertIn(child.pid, tree.items)
            identity = (child.pid, tree.items[child.pid]["created"])
            before = tree.accounting.records[identity]["cpu_seconds"]
            child.communicate(input="run\n", timeout=10)
            self.assertEqual(child.returncode, 0)
            tree.sample()
            self.assertTrue(tree.items[child.pid]["exited"])
            self.assertGreater(tree.accounting.records[identity]["cpu_seconds"] - before, .08)
            final = tree.accounting.records[identity]["cpu_seconds"]
            tree.sample()
            self.assertEqual(tree.accounting.records[identity]["cpu_seconds"], final)
        finally:
            if child is not None and child.poll() is None:
                # Only this test's own gated synthetic child is released.
                child.communicate(input="run\n", timeout=10)
            tree.close()


if __name__ == "__main__":
    unittest.main()
