"""Opt-in local coordination CLI. Never launches agents, builds or benchmarks."""
import argparse
from contextlib import contextmanager
from datetime import datetime, timedelta, timezone
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess
import tempfile
import time

AGENTS = {"WORKING", "TESTING", "READY", "BLOCKED", "QUOTA", "OFFLINE", "REVIEW"}
TASKS = {"TODO", "ASSIGNED", "TESTING", "REVIEW", "DONE", "BLOCKED"}
ACTIVE = {"ASSIGNED", "TESTING", "REVIEW"}
EVENTS = {"register", "observe", "error", "task", "assign", "result", "complete", "lease", "release", "pause", "resume", "discover"}
ID = re.compile(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,63}\Z")
UTC = timezone.utc


def instant():
    return datetime.now(UTC)


def stamp(value):
    return value.isoformat()


def parsed(value):
    result = datetime.fromisoformat(value)
    if result.tzinfo is None:
        raise ValueError("Timestamp needs a timezone")
    return result


def identifier(value):
    if not isinstance(value, str) or not ID.fullmatch(value):
        raise ValueError("Invalid identifier")
    return value


def evidence(value):
    if not isinstance(value, str) or not value.strip() or len(value) > 4096:
        raise ValueError("Nonempty evidence of at most 4096 characters is required")
    return value


def claim(value):
    value = value.replace("\\", "/")
    if (not value or ":" in value or value.startswith("/") or
            any(p in {"", ".", ".."} for p in value.split("/")) or
            any(ord(c) < 32 or c in "|`<>*?[]" for c in value)):
        raise ValueError("File claims must be portable repository-relative paths")
    return str(PurePosixPath(value)).casefold()


def overlap(first, second):
    return first == second or first.startswith(second + "/") or second.startswith(first + "/")


def empty():
    return {"schema": 1, "seq": 0, "paused": False, "agents": {}, "tasks": {}, "lease": None, "commits": {}}


def validate(s):
    if (set(s) != set(empty()) or type(s["schema"]) is not int or s["schema"] != 1 or type(s["seq"]) is not int or
            s["seq"] < 0 or type(s["paused"]) is not bool):
        raise ValueError("Unsupported or corrupt state")
    for key in ("agents", "tasks", "commits"):
        if not isinstance(s[key], dict) or len(s[key]) > 500:
            raise ValueError("Invalid registry or registry limit reached")
    for name, a in s["agents"].items():
        identifier(name)
        if set(a) != {"state", "observed", "evidence", "retry", "session"} or a["state"] not in AGENTS:
            raise ValueError("Invalid agent state")
        parsed(a["observed"])
        evidence(a["evidence"])
        if a["session"] is not None:
            if set(a["session"]) != {"app", "conversation", "worktree"}:
                raise ValueError("Invalid session registry")
            for field in ("app", "conversation"):
                evidence(a["session"][field])
            if a["session"]["worktree"] is not None and claim(a["session"]["worktree"]) != a["session"]["worktree"]:
                raise ValueError("Worktree must be a portable central-relative path")
        r = a["retry"]
        if r is not None:
            if set(r) != {"kind", "attempts", "recorded", "after"} or r["kind"] not in {"quota", "temporary"}:
                raise ValueError("Invalid retry record")
            if type(r["attempts"]) is not int or not 1 <= r["attempts"] <= 30:
                raise ValueError("Invalid retry attempts")
            if r["kind"] == "temporary":
                if (parsed(r["after"]) - parsed(r["recorded"])).total_seconds() < 180:
                    raise ValueError("Temporary retry must wait at least three minutes")
            elif r["after"] is not None:
                raise ValueError("Confirmed quota has no automatic retry")
            parsed(r["recorded"])
    for name, t in s["tasks"].items():
        identifier(name)
        if (set(t) != {"priority", "owner", "status", "dependencies", "claims", "acceptance", "verified", "result"}
                or t["priority"] not in {"P0", "P1", "P2", "P3", "P4"} or t["status"] not in TASKS):
            raise ValueError("Invalid task")
        if t["owner"] is not None:
            identifier(t["owner"])
        for field in ("dependencies", "claims", "acceptance", "verified"):
            if not isinstance(t[field], list) or len(t[field]) > 100:
                raise ValueError("Invalid task list")
        for dep in t["dependencies"]:
            identifier(dep)
        for path in t["claims"]:
            if claim(path) != path:
                raise ValueError("Noncanonical claim")
        if not t["acceptance"]:
            raise ValueError("Acceptance criteria are required")
        for item in t["acceptance"] + t["verified"]:
            evidence(item)
        if t["result"] is not None:
            if set(t["result"]) != {"outcome", "evidence", "at"} or t["result"]["outcome"] not in {"pass", "fail", "partial"}:
                raise ValueError("Invalid result")
            evidence(t["result"]["evidence"])
            parsed(t["result"]["at"])
    lease = s["lease"]
    if lease is not None:
        if set(lease) != {"owner", "kind", "expires", "evidence"} or lease["kind"] not in {"build", "benchmark"}:
            raise ValueError("Invalid resource lease")
        identifier(lease["owner"])
        parsed(lease["expires"])
        evidence(lease["evidence"])
    for sha, record in s["commits"].items():
        if not re.fullmatch(r"[0-9a-f]{40,64}", sha) or set(record) != {"state", "observed"} or record["state"] != "REVIEW":
            raise ValueError("Invalid discovered commit")
        parsed(record["observed"])
    return s


def safe_existing(path):
    for part in [path, *path.parents]:
        if part.is_symlink() or (part.exists() and getattr(part.stat(), "st_file_attributes", 0) & 0x400):
            raise ValueError("Reparse/symlink storage paths are not supported")


def atomic(path, content):
    safe_existing(path)
    fd, temporary = tempfile.mkstemp(prefix=".overseer-", dir=path.parent)
    try:
        with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as stream:
            stream.write(content)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


class Store:
    def __init__(self, directory):
        self.path = Path(directory).absolute()
        safe_existing(self.path)
        if any((part / ".git").exists() for part in [self.path, *self.path.parents]):
            raise ValueError("Private state must stay outside repository trees")
        self.path.mkdir(parents=True, exist_ok=True, mode=0o700)

    @contextmanager
    def lock(self, timeout=3):
        lock = self.path / "write.lock"
        safe_existing(lock)
        deadline = time.monotonic() + timeout
        while True:
            try:
                fd = os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
                break
            except FileExistsError:
                if time.monotonic() >= deadline:
                    raise TimeoutError("OVERSEER is locked; never remove a live writer's lock")
                time.sleep(.05)
        try:
            os.write(fd, str(os.getpid()).encode("ascii"))
            yield
        finally:
            os.close(fd)
            lock.unlink()

    def events(self):
        log = self.path / "events.jsonl"
        safe_existing(log)
        if not log.exists():
            return []
        if log.stat().st_size > 16 * 1024 * 1024:
            raise ValueError("Journal exceeds 16 MiB; preserve and archive it before continuing")
        raw = log.read_text(encoding="utf-8")
        if raw and not raw.endswith("\n"):
            raise ValueError("Incomplete journal tail; preserve evidence and recover manually")
        events = [json.loads(line) for line in raw.splitlines()]
        for seq, event in enumerate(events, 1):
            if set(event) != {"seq", "at", "kind", "subject", "state"} or event["seq"] != seq:
                raise ValueError("Invalid journal sequence")
            parsed(event["at"])
            identifier(event["subject"])
            if event["kind"] not in EVENTS:
                raise ValueError("Invalid journal event")
            if event["state"]["seq"] != seq:
                raise ValueError("Journal/state mismatch")
            validate(event["state"])
        return events

    def load(self):
        events = self.events()
        cached = self.path / "state.json"
        safe_existing(cached)
        if events:
            # The fsynced journal is authoritative if a crash happened before
            # the atomic cache replacement. Never discard an incomplete journal.
            return events[-1]["state"]
        if cached.exists():
            raise ValueError("State cache has no journal; manual recovery required")
        return empty()

    def change(self, kind, subject, operation, now=None):
        if kind not in EVENTS:
            raise ValueError("Invalid event kind")
        with self.lock():
            s = self.load()
            before = json.dumps(s, sort_keys=True)
            operation(s)
            validate(s)
            if json.dumps(s, sort_keys=True) == before:
                return s
            s["seq"] += 1
            validate(s)
            event = {"seq": s["seq"], "at": stamp(now or instant()), "kind": kind,
                     "subject": identifier(subject), "state": s}
            line = json.dumps(event, ensure_ascii=True) + "\n"
            if (self.path / "events.jsonl").exists() and (self.path / "events.jsonl").stat().st_size + len(line) > 16 * 1024 * 1024:
                raise ValueError("Journal limit reached; archive before continuing")
            descriptor = os.open(self.path / "events.jsonl", os.O_WRONLY | os.O_CREAT | os.O_APPEND, 0o600)
            with os.fdopen(descriptor, "a", encoding="utf-8", newline="\n") as stream:
                stream.write(line)
                stream.flush()
                os.fsync(stream.fileno())
            atomic(self.path / "state.json", json.dumps(s, indent=2) + "\n")
            return s


def register(s, name, app, conversation, worktree, now):
    identifier(name)
    mapping = {"app": evidence(app), "conversation": evidence(conversation), "worktree": claim(worktree) if worktree is not None else None}
    existing = s["agents"].get(name)
    if existing is not None and existing["session"] == mapping:
        return
    # A changed mapping is not proof the newly mapped conversation is working.
    retry = existing["retry"] if existing else None
    s["agents"][name] = {"state": "QUOTA" if retry and retry["kind"] == "quota" else "OFFLINE",
                          "observed": stamp(now), "evidence": "Session mapping recorded; runtime state unobserved",
                          "retry": retry, "session": mapping}


def observe(s, name, state, proof, now):
    identifier(name)
    if state not in AGENTS:
        raise ValueError("Invalid observed state")
    old = s["agents"].get(name, {}).get("retry")
    retry = old if old and old["kind"] == "temporary" and parsed(old["after"]) > now else None
    session = s["agents"].get(name, {}).get("session")
    s["agents"][name] = {"state": state, "observed": stamp(now), "evidence": evidence(proof), "retry": retry, "session": session}


def record_error(s, name, kind, proof, now):
    identifier(name)
    old = s["agents"].get(name, {}).get("retry")
    attempts = min(30, old["attempts"] + 1 if old and old["kind"] == kind else 1)
    after = stamp(now + timedelta(seconds=min(3600, 180 * 2 ** (attempts - 1)))) if kind == "temporary" else None
    session = s["agents"].get(name, {}).get("session")
    s["agents"][name] = {"state": "QUOTA" if kind == "quota" else "BLOCKED", "observed": stamp(now),
                            "evidence": evidence(proof), "retry": {"kind": kind, "attempts": attempts, "recorded": stamp(now), "after": after}, "session": session}


def add_task(s, name, priority, dependencies, claims, acceptance):
    identifier(name)
    if name in s["tasks"] or name in dependencies:
        raise ValueError("Duplicate task or self dependency")
    s["tasks"][name] = {"priority": priority, "owner": None, "status": "TODO",
                         "dependencies": dependencies, "claims": sorted(set(map(claim, claims))),
                         "acceptance": acceptance, "verified": [], "result": None}


def assign(s, task, agent, now):
    if s["paused"]:
        raise ValueError("OVERSEER is paused")
    a, t = s["agents"][agent], s["tasks"][task]
    age = (now - parsed(a["observed"])).total_seconds()
    if a["state"] != "READY" or not 0 <= age <= 300 or a["retry"]:
        raise ValueError("Agent needs fresh confirmed READY evidence and no retry block")
    if t["status"] != "TODO" or any(s["tasks"].get(d, {}).get("status") != "DONE" for d in t["dependencies"]):
        raise ValueError("Task is not ready or dependencies are unresolved")
    for other in s["tasks"].values():
        if other["status"] in ACTIVE and (other["owner"] == agent or any(overlap(x, y) for x in t["claims"] for y in other["claims"])):
            raise ValueError("Agent or claimed files are already reserved")
    t["owner"], t["status"] = agent, "ASSIGNED"
    # Reservation is not message delivery and must never infer WORKING.


def result(s, task, outcome, proof, now):
    t = s["tasks"][task]
    if t["owner"] is None or t["status"] not in ACTIVE:
        raise ValueError("Task has no active assignment")
    t["result"] = {"outcome": outcome, "evidence": evidence(proof), "at": stamp(now)}
    t["status"] = "REVIEW"


def complete(s, task, proofs):
    t = s["tasks"][task]
    if t["status"] != "REVIEW" or not t["result"] or t["result"]["outcome"] != "pass" or len(proofs) != len(t["acceptance"]):
        raise ValueError("Explicit passing review and evidence for each acceptance criterion required")
    t["verified"], t["status"] = list(map(evidence, proofs)), "DONE"


def lease(s, owner, kind, seconds, proof, now):
    if s["paused"] or s["lease"] is not None:
        raise ValueError("Paused or heavy resource already leased; expired leases require explicit release")
    if owner not in s["agents"] or s["agents"][owner]["state"] in {"OFFLINE", "QUOTA", "BLOCKED"} or not 30 <= seconds <= 3600:
        raise ValueError("Invalid lease owner or duration")
    s["lease"] = {"owner": owner, "kind": kind, "expires": stamp(now + timedelta(seconds=seconds)), "evidence": evidence(proof)}


def release(s, owner, proof):
    evidence(proof)
    if not s["lease"] or s["lease"]["owner"] != owner:
        raise ValueError("Only the recorded owner may release the resource")
    s["lease"] = None


def export(store, repo):
    with store.lock():
        s, events = store.load(), store.events()
        heading = "<!-- Generated local snapshot. Evidence bodies and personal paths omitted. -->\n"
        agent_rows = [f"| {name} | {a['state']} | {a['observed']} | {hashlib.sha256(a['evidence'].encode()).hexdigest()[:12]} |"
                      for name, a in sorted(s["agents"].items())]
        state = heading + f"# OVERSEER\n\nPaused: {s['paused']}. Journal sequence: {s['seq']}.\n\n| Agent | Observed state | Observed UTC | Evidence SHA256 prefix |\n|---|---|---|---|\n" + "\n".join(agent_rows) + "\n"
        if s["lease"]:
            state += f"\nResource: {s['lease']['kind']}, owner {s['lease']['owner']}, expires {s['lease']['expires']}; verify/release explicitly.\n"
        rows = [f"| {name} | {t['priority']} | {t['owner'] or '-'} | {t['status']} | {', '.join(t['dependencies']) or '-'} | {len(t['claims'])} | {len(t['verified'])}/{len(t['acceptance'])} |"
                for name, t in sorted(s["tasks"].items(), key=lambda item: (item[1]["priority"], item[0]))]
        tasks = heading + "# Tasks\n\n| Task | Priority | Owner | Status | Dependencies | File claims | Acceptance evidence |\n|---|---|---|---|---|---|---|\n" + "\n".join(rows) + "\n"
        results = heading + "# Results\n\nAssignments are reservations, not proof of dispatch or execution. Commits require review.\n\n" + "\n".join(f"- {e['at']} {e['kind']} {e['subject']} (#{e['seq']})" for e in events[-100:]) + "\n"
        for name, body in (("OVERSEER-STATE.md", state), ("OVERSEER-TASKS.md", tasks), ("OVERSEER-RESULTS.md", results)):
            atomic(Path(repo) / name, body)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--state-dir", type=Path, default=Path.home() / "Desktop/nort/reports/overseer")
    sub = p.add_subparsers(dest="command", required=True)
    for cmd in ("status", "pause", "resume"):
        sub.add_parser(cmd)
    q = sub.add_parser("register"); q.add_argument("agent"); q.add_argument("--app", required=True); q.add_argument("--session", required=True); q.add_argument("--worktree")
    q = sub.add_parser("observe"); q.add_argument("agent"); q.add_argument("state", choices=sorted(AGENTS)); q.add_argument("--evidence", required=True)
    q = sub.add_parser("error"); q.add_argument("agent"); q.add_argument("kind", choices=("quota", "temporary")); q.add_argument("--evidence", required=True)
    q = sub.add_parser("task"); q.add_argument("task"); q.add_argument("--priority", choices=("P0", "P1", "P2", "P3", "P4"), required=True); q.add_argument("--depends", action="append", default=[]); q.add_argument("--claim", action="append", default=[]); q.add_argument("--accept", action="append", required=True)
    q = sub.add_parser("assign"); q.add_argument("task"); q.add_argument("agent")
    q = sub.add_parser("result"); q.add_argument("task"); q.add_argument("outcome", choices=("pass", "fail", "partial")); q.add_argument("--evidence", required=True)
    q = sub.add_parser("complete"); q.add_argument("task"); q.add_argument("--accept-evidence", action="append", required=True)
    q = sub.add_parser("lease"); q.add_argument("agent"); q.add_argument("kind", choices=("build", "benchmark")); q.add_argument("--seconds", type=int, default=1800); q.add_argument("--evidence", required=True)
    q = sub.add_parser("release"); q.add_argument("agent"); q.add_argument("--evidence", required=True)
    for cmd in ("discover", "export"):
        sub.add_parser(cmd).add_argument("--repo", type=Path, required=True)
    a = p.parse_args(); now = instant(); store = Store(a.state_dir)
    operations = {
        "register": lambda s: register(s, a.agent, a.app, a.session, a.worktree, now),
        "observe": lambda s: observe(s, a.agent, a.state, a.evidence, now),
        "error": lambda s: record_error(s, a.agent, a.kind, a.evidence, now),
        "task": lambda s: add_task(s, a.task, a.priority, a.depends, a.claim, a.accept),
        "assign": lambda s: assign(s, a.task, a.agent, now),
        "result": lambda s: result(s, a.task, a.outcome, a.evidence, now),
        "complete": lambda s: complete(s, a.task, a.accept_evidence),
        "lease": lambda s: lease(s, a.agent, a.kind, a.seconds, a.evidence, now),
        "release": lambda s: release(s, a.agent, a.evidence),
        "pause": lambda s: s.update(paused=True), "resume": lambda s: s.update(paused=False),
    }
    if a.command == "export":
        export(store, a.repo)
    elif a.command == "status":
        s = store.load(); print(json.dumps({"paused": s["paused"], "agents": {k: v["state"] for k, v in s["agents"].items()}, "tasks": {k: v["status"] for k, v in s["tasks"].items()}, "resource": None if not s["lease"] else s["lease"]["kind"]}))
    elif a.command == "discover":
        output = subprocess.run(["git", "-C", str(a.repo), "log", "--all", "--format=%H", "--max-count=100"], check=True, capture_output=True, text=True, timeout=10, env=dict(os.environ, GIT_OPTIONAL_LOCKS="0"))
        shas = set(output.stdout.splitlines())
        def discovered(s):
            for sha in shas:
                s["commits"].setdefault(sha, {"state": "REVIEW", "observed": stamp(now)})
        store.change("discover", "git", discovered, now)
    else:
        store.change(a.command, getattr(a, "task", None) or getattr(a, "agent", None) or "control", operations[a.command], now)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as error:
        raise SystemExit(f"OVERSEER refused: {error}")
