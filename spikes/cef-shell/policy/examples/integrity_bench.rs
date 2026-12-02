// M0027/FORTRESS: measures the real cost of the SQLite integrity hardening
// (WAL, synchronous=FULL) and of the quick_check gate added to Store::open.
// Synthetic data only; no personal profiles are touched.
use rusqlite::{Connection, TransactionBehavior};
use std::path::Path;
use std::time::{Duration, Instant};

fn open(dir: &Path, mode: &str) -> Connection {
    let db = Connection::open(dir.join("bench.sqlite3")).unwrap();
    match mode {
        "wal-full" => db
            .execute_batch("PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL;")
            .unwrap(),
        "wal-normal" => db
            .execute_batch("PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL;")
            .unwrap(),
        _ => {}
    }
    db.execute_batch("CREATE TABLE IF NOT EXISTS t(id INTEGER PRIMARY KEY, v TEXT);")
        .unwrap();
    db
}

fn commits(db: &mut Connection, n: usize) -> Duration {
    let start = Instant::now();
    for i in 0..n {
        let tx = db
            .transaction_with_behavior(TransactionBehavior::Immediate)
            .unwrap();
        tx.execute("INSERT INTO t(v) VALUES(?1)", [format!("v{i}")])
            .unwrap();
        tx.commit().unwrap();
    }
    start.elapsed()
}

fn quick_check(db: &Connection) -> (Duration, String) {
    let start = Instant::now();
    let result: String = db
        .pragma_query_value(None, "quick_check", |row| row.get(0))
        .unwrap();
    (start.elapsed(), result)
}

fn measure(dir: &Path, mode: &str, n: usize) -> (Duration, Duration, String) {
    let mut db = open(dir, mode);
    let commit = commits(&mut db, n);
    let (check, result) = quick_check(&db);
    (commit, check, result)
}

fn main() {
    let n: usize = std::env::args()
        .nth(1)
        .and_then(|value| value.parse().ok())
        .unwrap_or(200);
    let root = std::env::temp_dir().join(format!("nort_integrity_bench_{}", std::process::id()));
    let modes = ["default", "wal-full", "wal-normal"];
    println!("commits={n} (synthetic rows, single-connection IMMEDIATE transactions)");
    for mode in modes {
        let _ = std::fs::remove_dir_all(&root);
        std::fs::create_dir_all(&root).unwrap();
        let (commit, check, result) = measure(&root, mode, n);
        println!(
            "{mode:>10}: commit={commit:?} quick_check={check:?} ({result}) check/commit={:.2}%",
            check.as_secs_f64() / commit.as_secs_f64() * 100.0
        );
    }
    let _ = std::fs::remove_dir_all(&root);
}
