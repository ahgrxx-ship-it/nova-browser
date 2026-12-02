// M0052/FORTRESS ZERO ACTIVE: microbench of the SQLite operations that run on
// the storage worker during active browsing. Reports per-op CPU time so a
// before/after comparison is possible. Synthetic data only.
use nort_spike_policy::active_cpu_bench;
use std::time::Instant;

fn main() {
    let n: usize = std::env::args()
        .nth(1)
        .and_then(|v| v.parse().ok())
        .unwrap_or(2000);
    let root = std::env::temp_dir().join(format!("nort-active-cpu-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&root);
    std::fs::create_dir_all(&root).unwrap();

    let bench = active_cpu_bench::prepare(&root, n);
    println!("iterations={n} (synthetic profile)");

    let t = Instant::now();
    for i in 0..n {
        bench.visit(&format!("https://example.com/{i}"));
    }
    println!(
        "visit      total={:?} per-op={:?}",
        t.elapsed(),
        t.elapsed() / n as u32
    );

    let t = Instant::now();
    for i in 0..n {
        bench.bookmarked("https://example.com/0");
    }
    println!(
        "bookmarked total={:?} per-op={:?}",
        t.elapsed(),
        t.elapsed() / n as u32
    );

    let t = Instant::now();
    for _ in 0..n {
        bench.list();
    }
    println!(
        "list       total={:?} per-op={:?}",
        t.elapsed(),
        t.elapsed() / n as u32
    );

    let t = Instant::now();
    for _ in 0..n {
        bench.suggest();
    }
    println!(
        "suggest    total={:?} per-op={:?}",
        t.elapsed(),
        t.elapsed() / n as u32
    );

    let _ = std::fs::remove_dir_all(&root);
}
