//! NORT CoreX Benchmark Lab CLI.
//!
//! Subcommands:
//! - `run`     — calibrate, warm up and replicate every selected scenario,
//!               printing a table and optionally writing JSON/CSV evidence.
//! - `compare` — noise-aware before/after comparison of two JSON reports.
//! - `list`    — describe the built-in scenarios.

use corex_benchmark_lab::engine::{run_scenario, RunConfig, Scenario};
use corex_benchmark_lab::report::{
    self, build_meta, build_report, print_comparison, write_csv, write_json, Report,
};
use corex_benchmark_lab::scenarios;
use std::time::Instant;
use std::{env, process};

struct RunOptions {
    only: Vec<String>,
    replicas: u32,
    target_ms: u64,
    warmup: u32,
    json: Option<String>,
    csv: Option<String>,
}

impl Default for RunOptions {
    fn default() -> Self {
        Self {
            only: Vec::new(),
            replicas: 15,
            target_ms: 200,
            warmup: 3,
            json: None,
            csv: None,
        }
    }
}

fn usage() -> String {
    "NORT CoreX Benchmark Lab — reproducible micro-benchmarks with replication\n\
     \n\
     Usage:\n\
     \x20 corex-benchmark-lab run [options]\n\
     \x20 corex-benchmark-lab compare <before.json> <after.json>\n\
     \x20 corex-benchmark-lab list\n\
     \n\
     run options:\n\
     \x20 --scenario <name>   Run only this scenario (repeatable).\n\
     \x20 --replicas <n>      Timed batches per scenario (default 15).\n\
     \x20 --target-ms <n>     Target duration per batch (default 200).\n\
     \x20 --warmup <n>        Untimed warmup batches (default 3).\n\
     \x20 --quick             Short run: 5 replicas, 50 ms, 1 warmup.\n\
     \x20 --json <path>       Write a JSON report (schema corex-benchmark-lab/1).\n\
     \x20 --csv <path>        Write a CSV summary (one row per scenario).\n\
     \n\
     compare options:\n\
     \x20 --json <path>       Also write the comparison as JSON.\n\
     \n\
     Notes:\n\
     \x20 - The replica (one timed batch) is the unit of analysis; the\n\
     \x20   median is the headline number, CV/MAD describe dispersion.\n\
     \x20 - A verdict of 'no change' means |delta| <= combined noise:\n\
     \x20   turbo, thermals and background processes can move a single\n\
     \x20   run by a few percent. Re-run before believing small deltas.\n\
     \x20 - Scenarios are deterministic, CPU/memory-only, with no I/O,\n\
     \x20   no network and no security-relevant behavior.\n"
        .to_string()
}

fn parse_run_args(args: &[String]) -> Result<RunOptions, String> {
    let mut opts = RunOptions::default();
    let mut i = 0;
    while i < args.len() {
        let arg = args[i].as_str();
        let value = |i: usize| -> Result<&String, String> {
            args.get(i + 1)
                .ok_or_else(|| format!("{arg} requires a value"))
        };
        let mut advance = 1;
        match arg {
            "--scenario" => {
                opts.only.push(value(i)?.clone());
                advance = 2;
            }
            "--replicas" => {
                let v = value(i)?;
                opts.replicas = v.parse().map_err(|_| format!("invalid --replicas: {v}"))?;
                if opts.replicas == 0 {
                    return Err("--replicas must be >= 1".to_string());
                }
                advance = 2;
            }
            "--target-ms" => {
                let v = value(i)?;
                opts.target_ms = v.parse().map_err(|_| format!("invalid --target-ms: {v}"))?;
                if opts.target_ms < 10 {
                    return Err("--target-ms must be >= 10".to_string());
                }
                advance = 2;
            }
            "--warmup" => {
                let v = value(i)?;
                opts.warmup = v.parse().map_err(|_| format!("invalid --warmup: {v}"))?;
                advance = 2;
            }
            "--quick" => {
                opts.replicas = 5;
                opts.target_ms = 50;
                opts.warmup = 1;
            }
            "--json" => {
                opts.json = Some(value(i)?.clone());
                advance = 2;
            }
            "--csv" => {
                opts.csv = Some(value(i)?.clone());
                advance = 2;
            }
            other => return Err(format!("unknown argument: {other}")),
        }
        i += advance;
    }
    Ok(opts)
}

fn select_scenarios(only: &[String]) -> Result<Vec<Box<dyn Scenario>>, String> {
    let mut all = scenarios::all();
    if only.is_empty() {
        return Ok(all);
    }
    let mut picked: Vec<Box<dyn Scenario>> = Vec::new();
    for name in only {
        // Ignore duplicates: selecting the same scenario twice would only
        // waste time, not change the report.
        if picked.iter().any(|s| s.name() == name) {
            continue;
        }
        match all.iter().position(|s| s.name() == name) {
            Some(idx) => picked.push(all.remove(idx)),
            None => {
                let mut known: Vec<&str> = all.iter().map(|s| s.name()).collect();
                known.extend(picked.iter().map(|s| s.name()));
                known.sort_unstable();
                return Err(format!(
                    "unknown scenario '{name}' (available: {})",
                    known.join(", ")
                ));
            }
        }
    }
    Ok(picked)
}

fn main() {
    let args: Vec<String> = env::args().collect();
    let (cmd, rest) = match args.get(1).map(|s| s.as_str()) {
        Some("run") => ("run", &args[2..]),
        Some("compare") => ("compare", &args[2..]),
        Some("list") => ("list", &args[2..]),
        Some("--help") | Some("-h") | Some("help") | None => {
            print!("{}", usage());
            return;
        }
        Some(other) => {
            eprintln!("error: unknown subcommand '{other}'\n");
            eprint!("{}", usage());
            process::exit(2);
        }
    };

    let result = match cmd {
        "run" => cmd_run(rest),
        "compare" => cmd_compare(rest),
        "list" => cmd_list(),
        _ => unreachable!(),
    };
    if let Err(e) = result {
        eprintln!("error: {e}");
        process::exit(1);
    }
}

fn cmd_list() -> Result<(), String> {
    for s in scenarios::all() {
        println!("{:<20} {}", s.name(), s.description());
    }
    Ok(())
}

fn cmd_run(args: &[String]) -> Result<(), String> {
    let opts = parse_run_args(args)?;
    let selected = select_scenarios(&opts.only)?;
    let cfg = RunConfig {
        replicas: opts.replicas,
        target_replica_ms: opts.target_ms,
        warmup: opts.warmup,
    };

    let notes = if opts.replicas <= 5 {
        vec!["quick mode: low replica count, treat deltas as indicative".to_string()]
    } else {
        vec![]
    };

    println!(
        "benchmark-lab: {} scenario(s) · {} replicas · target {} ms · {} warmup · {} logical CPU(s)",
        selected.len(),
        cfg.replicas,
        cfg.target_replica_ms,
        cfg.warmup,
        std::thread::available_parallelism()
            .map(|n| n.get())
            .unwrap_or(1)
    );
    println!();

    let wall = Instant::now();
    let mut results = Vec::with_capacity(selected.len());
    for s in &selected {
        print!("{:<20} ", s.name());
        let t0 = Instant::now();
        let r = run_scenario(s.as_ref(), &cfg)?;
        let took = t0.elapsed();
        println!(
            "median {:>12} · cv {:>5.1}% · {} replicas · {} iters · {:.1} s{}",
            fmt_ns(r.stats.median),
            r.stats.cv_pct,
            r.stats.replicas,
            r.iters_per_replica,
            took.as_secs_f64(),
            if r.unstable { "  ⚠ unstable" } else { "" }
        );
        results.push(r);
    }
    let total = wall.elapsed();

    println!();
    println!(
        "{:<20} {:>14} {:>14} {:>8} {:>9}",
        "scenario", "median", "p95", "cv%", "min–max"
    );
    for r in &results {
        println!(
            "{:<20} {:>14} {:>14} {:>8.1} {:>9}",
            r.name,
            fmt_ns(r.stats.median),
            fmt_ns(r.stats.p95),
            r.stats.cv_pct,
            format!("{}–{}", fmt_ns(r.stats.min), fmt_ns(r.stats.max))
        );
    }

    let unstable: Vec<&str> = results
        .iter()
        .filter(|r| r.unstable)
        .map(|r| r.name.as_str())
        .collect();
    if !unstable.is_empty() {
        println!(
            "\n⚠ unstable (cv > 5%): {} — re-run with more replicas or a quieter machine",
            unstable.join(", ")
        );
    }
    println!(
        "\ntotal {:.1} s · date {} · os {} {} · noise sources (turbo, thermals, background \
         load) are NOT controlled: prefer median over mean and re-run before believing small deltas",
        total.as_secs_f64(),
        report::now_utc_iso(),
        std::env::consts::OS,
        std::env::consts::ARCH
    );

    let rep = build_report(
        build_meta(cfg.replicas, cfg.target_replica_ms, cfg.warmup, notes),
        results,
    );
    if let Some(path) = &opts.json {
        write_json(&rep, path)?;
        println!("JSON: {path}");
    }
    if let Some(path) = &opts.csv {
        write_csv(&rep, path)?;
        println!("CSV: {path}");
    }
    Ok(())
}

fn cmd_compare(args: &[String]) -> Result<(), String> {
    let mut paths: Vec<String> = Vec::new();
    let mut json_out: Option<String> = None;
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--json" => {
                let v = args
                    .get(i + 1)
                    .ok_or_else(|| "--json requires a value".to_string())?;
                json_out = Some(v.clone());
                i += 2;
            }
            other if other.starts_with("--") => return Err(format!("unknown argument: {other}")),
            other => {
                paths.push(other.to_string());
                i += 1;
            }
        }
    }
    if paths.len() != 2 {
        return Err("usage: compare <before.json> <after.json>".to_string());
    }

    let before: Report = report::read_json(&paths[0])?;
    let after: Report = report::read_json(&paths[1])?;
    let cmp = report::compare(&before, &after);

    println!(
        "before: {} ({}) · after: {} ({})\n",
        paths[0], before.meta.date_utc, paths[1], after.meta.date_utc
    );
    print_comparison(&cmp);

    let improved = cmp
        .iter()
        .filter(|c| c.verdict == report::Verdict::Improvement)
        .count();
    let regressed = cmp
        .iter()
        .filter(|c| c.verdict == report::Verdict::Regression)
        .count();
    let unchanged = cmp
        .iter()
        .filter(|c| c.verdict == report::Verdict::NoChange)
        .count();
    println!(
        "\n{improved} improved · {regressed} regressed · {unchanged} within noise. \
         Verdicts are relative to combined CV with a 2% floor."
    );

    if let Some((median_delta, n)) = report::systematic_shift(&cmp) {
        println!(
            "\n⚠ SYSTEMATIC SHIFT: {n} comparable scenarios moved in the same direction \
             (median {median_delta:+.1}%). This is a machine-state effect (cold caches, \
             first-run binary scan, CPU ramp, thermals), not {n} independent code changes: \
             re-run both sides on a warm machine, ideally interleaving A/B/A/B runs, before \
             trusting any single delta."
        );
    }

    if let Some(path) = json_out {
        let json =
            serde_json::to_string_pretty(&cmp).map_err(|e| format!("json encode error: {e}"))?;
        std::fs::write(&path, json).map_err(|e| format!("cannot write {path}: {e}"))?;
        println!("JSON: {path}");
    }
    Ok(())
}

/// Human-friendly nanoseconds: ns → µs → ms.
fn fmt_ns(ns: f64) -> String {
    if ns >= 1_000_000.0 {
        format!("{:.2} ms", ns / 1_000_000.0)
    } else if ns >= 1_000.0 {
        format!("{:.2} µs", ns / 1_000.0)
    } else {
        format!("{:.1} ns", ns)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_full_run_invocation() {
        let args: Vec<String> = [
            "--scenario",
            "sort-10k",
            "--scenario",
            "memcpy-1m",
            "--replicas",
            "7",
            "--target-ms",
            "100",
            "--warmup",
            "2",
            "--json",
            "out.json",
            "--csv",
            "out.csv",
        ]
        .iter()
        .map(|s| s.to_string())
        .collect();
        let opts = parse_run_args(&args).expect("parses");
        assert_eq!(opts.only, vec!["sort-10k", "memcpy-1m"]);
        assert_eq!(opts.replicas, 7);
        assert_eq!(opts.target_ms, 100);
        assert_eq!(opts.warmup, 2);
        assert_eq!(opts.json.as_deref(), Some("out.json"));
        assert_eq!(opts.csv.as_deref(), Some("out.csv"));
    }

    #[test]
    fn quick_flag_overrides_defaults() {
        let opts = parse_run_args(&["--quick".to_string()]).expect("parses");
        assert_eq!(opts.replicas, 5);
        assert_eq!(opts.target_ms, 50);
        assert_eq!(opts.warmup, 1);
    }

    #[test]
    fn rejects_zero_replicas_and_tiny_target() {
        assert!(parse_run_args(&["--replicas".into(), "0".into()]).is_err());
        assert!(parse_run_args(&["--target-ms".into(), "5".into()]).is_err());
        assert!(parse_run_args(&["--bogus".into()]).is_err());
        assert!(parse_run_args(&["--json".into()]).is_err());
    }

    #[test]
    fn scenario_selection_rejects_unknown_names() {
        assert!(select_scenarios(&["nope".to_string()]).is_err());
        let picked = select_scenarios(&["sort-10k".to_string()]).expect("known name");
        assert_eq!(picked.len(), 1);
        assert_eq!(picked[0].name(), "sort-10k");
        let all = select_scenarios(&[]).expect("default");
        assert!(all.len() >= 5);
    }

    #[test]
    fn fmt_ns_scales() {
        assert_eq!(fmt_ns(842.0), "842.0 ns");
        assert_eq!(fmt_ns(12_500.0), "12.50 µs");
        assert_eq!(fmt_ns(2_500_000.0), "2.50 ms");
    }
}
