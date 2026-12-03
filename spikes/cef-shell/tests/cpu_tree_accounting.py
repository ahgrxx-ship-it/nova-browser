"""Pure accounting for the opt-in Windows CPU probe; no production observer."""

import math


def child_within_parent_lifetime(child_created, parent_created, parent_exited):
    """A reused parent PID must not attach an unrelated younger process."""
    return child_created >= parent_created and (
        not parent_exited or child_created <= parent_exited
    )


def nearest_rank(values, percentile):
    if not values:
        return None
    ordered = sorted(values)
    return ordered[max(0, math.ceil(percentile * len(ordered)) - 1)]


class CpuAccounting:
    """Keep monotonic per-identity deltas, including a retained process's exit."""

    def __init__(self):
        self.records = {}
        self.counter_regressions = 0

    def observe(self, identity, cpu_seconds, *, include_lifetime=False):
        if not math.isfinite(cpu_seconds) or cpu_seconds < 0:
            raise ValueError("Invalid cumulative CPU counter")
        record = self.records.get(identity)
        if record is None:
            baseline = 0.0 if include_lifetime else cpu_seconds
            record = {"baseline": baseline, "last": cpu_seconds,
                      "cpu_seconds": cpu_seconds - baseline}
            self.records[identity] = record
        elif cpu_seconds < record["last"]:
            self.counter_regressions += 1
        else:
            record["cpu_seconds"] += cpu_seconds - record["last"]
            record["last"] = cpu_seconds

    @property
    def total_seconds(self):
        return sum(record["cpu_seconds"] for record in self.records.values())


def summarize_intervals(intervals, logical_processors):
    """Percentiles are sampled interval CPU, not instantaneous utilization."""
    if logical_processors < 1:
        raise ValueError("Logical processor count must be positive")
    if any(item["seconds"] <= 0 or item["cpu_seconds"] < 0 for item in intervals):
        raise ValueError("Invalid measurement interval")
    elapsed = sum(item["seconds"] for item in intervals)
    cpu = sum(item["cpu_seconds"] for item in intervals)
    values = [100 * item["cpu_seconds"] / item["seconds"] / logical_processors
              for item in intervals]
    return {
        "cpu_seconds_observed": cpu,
        "cpu_machine_percent_mean": 100 * cpu / elapsed / logical_processors if elapsed else None,
        "cpu_machine_percent_max_interval": max(values) if values else None,
        "cpu_machine_percent_p95_interval": nearest_rank(values, .95),
        "cpu_machine_percent_p99_interval": nearest_rank(values, .99),
    }
