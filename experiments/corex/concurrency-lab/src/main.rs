//! NORT CoreX Concurrency Lab CLI.
//!
//! Runs every litmus/measurement against real threads and prints the
//! measured numbers; `--json` writes the evidence report.

use corex_concurrency_lab::report::{self, build_report, write_json};
use corex_concurrency_lab::{atomics, channels, litmus, lockorder};
use std::time::Instant;

struct Options {
    json: Option<String>,
    quick: bool,
}

fn usage() -> String {
    "NORT CoreX Concurrency Lab — measured synchronization behavior\n\
     \n\
     Usage:\n\
     \x20 corex-concurrency-lab [--json <path>] [--quick]\n\
     \n\
     Options:\n\
     \x20 --json <path>   Write the evidence report (corex-concurrency-lab/1).\n\
     \x20 --quick         Smaller inputs (still validates every claim).\n\
     \n\
     Experiments:\n\
     \x20 counter-mutex-vs-atomic         Mutex<u64> vs fetch_add(Relaxed)\n\
     \x20 channel-bounded-vs-unbounded    sync_channel(8) vs channel()\n\
     \x20 lost-update-check-then-act       deterministic logical race + atomic control\n\
     \x20 deadlock-opposite-lock-order     opposite order hangs, same order proceeds\n\
     \x20 lock-order-cycle-detector        refuses cycles before they hang\n\
     \n\
     Notes:\n\
     \x20 - Wall time is context only; correctness anchors are asserted.\n\
     \x20 - All litmus tests are safe Rust and deterministic by barriers.\n\
     \x20 - No test blocks forever: deadlocks use try_lock + deadline.\n"
        .to_string()
}

fn parse_args(args: &[String]) -> Result<Options, String> {
    let mut opts = Options {
        json: None,
        quick: false,
    };
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--json" => {
                let v = args
                    .get(i + 1)
                    .ok_or_else(|| "--json requires a value".to_string())?;
                opts.json = Some(v.clone());
                i += 2;
            }
            "--quick" => {
                opts.quick = true;
                i += 1;
            }
            other => return Err(format!("unknown argument: {other}")),
        }
    }
    Ok(opts)
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() > 1 && matches!(args[1].as_str(), "--help" | "-h" | "help") {
        print!("{}", usage());
        return;
    }
    let opts = match parse_args(&args[1..]) {
        Ok(o) => o,
        Err(e) => {
            eprintln!("error: {e}\n");
            eprint!("{}", usage());
            std::process::exit(2);
        }
    };
    if let Err(e) = run(&opts) {
        eprintln!("error: {e}");
        std::process::exit(1);
    }
}

fn run(opts: &Options) -> Result<(), String> {
    let (threads, counter_ops, messages, rounds, timeout_ms) = if opts.quick {
        (2, 50_000, 2_000, 50, 80)
    } else {
        (
            report::logical_cpus().max(2) as usize,
            1_000_000,
            50_000,
            500,
            300,
        )
    };

    println!(
        "concurrency-lab: {} logical CPU(s) · {} mode\n",
        report::logical_cpus(),
        if opts.quick { "quick" } else { "full" }
    );

    let t_total = Instant::now();
    let results = vec![
        atomics::counter_strategies(threads, counter_ops),
        channels::channel_strategies(messages),
        litmus::lost_update(rounds),
        litmus::deadlock(timeout_ms),
        lockorder::lock_order_demo(),
    ];

    for r in &results {
        println!("■ {} ", r.name);
        println!("  hipótesis: {}", r.hypothesis);
        for m in &r.measured {
            println!("    {:<28} {:>16.3} {}", m.key, m.value, m.unit);
        }
        println!("  veredicto: {}", r.verdict);
        for note in &r.notes {
            println!("  nota: {note}");
        }
        println!();
    }

    let failures = results
        .iter()
        .filter(|r| {
            r.verdict.contains("FALLO")
                || r.verdict.contains("inesperado")
                || r.verdict.contains("revisar")
        })
        .count();
    println!(
        "total: {} experimentos · {:.1} s · {} veredicto(s) a revisar",
        results.len(),
        t_total.elapsed().as_secs_f64(),
        failures
    );

    if let Some(path) = &opts.json {
        let rep = build_report(
            vec![
                format!("mode={}", if opts.quick { "quick" } else { "full" }),
                "wall time is context only; correctness anchors are asserted".to_string(),
                "all litmus tests are safe Rust, deterministic via barriers".to_string(),
            ],
            results,
        );
        write_json(&rep, path)?;
        println!("JSON: {path}");
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_json_and_quick() {
        let opts =
            parse_args(&["--quick".to_string(), "--json".into(), "r.json".into()]).expect("parses");
        assert!(opts.quick);
        assert_eq!(opts.json.as_deref(), Some("r.json"));
    }

    #[test]
    fn rejects_unknown_and_dangling_flags() {
        assert!(parse_args(&["--bogus".into()]).is_err());
        assert!(parse_args(&["--json".into()]).is_err());
        assert!(parse_args(&[]).is_ok());
    }

    #[test]
    fn usage_mentions_every_experiment() {
        let u = usage();
        for name in [
            "counter-mutex-vs-atomic",
            "channel-bounded-vs-unbounded",
            "lost-update-check-then-act",
            "deadlock-opposite-lock-order",
            "lock-order-cycle-detector",
        ] {
            assert!(u.contains(name), "usage missing {name}");
        }
    }
}
