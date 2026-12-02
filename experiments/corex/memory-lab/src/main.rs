//! NORT CoreX Memory Lab CLI.
//!
//! Runs every experiment against the real process allocator and prints the
//! measured numbers; `--json` writes the evidence report.

use corex_memory_lab::counting::CountingAllocator;
use corex_memory_lab::experiments::{self, ExperimentResult};
use corex_memory_lab::report::{self, build_report, write_json};

#[global_allocator]
static GLOBAL: CountingAllocator = CountingAllocator;

struct Options {
    json: Option<String>,
    quick: bool,
}

fn usage() -> String {
    "NORT CoreX Memory Lab — measured allocation behavior\n\
     \n\
     Usage:\n\
     \x20 corex-memory-lab [--json <path>] [--quick]\n\
     \n\
     Options:\n\
     \x20 --json <path>   Write the evidence report (corex-memory-lab/1).\n\
     \x20 --quick         Smaller inputs (still validates every claim).\n\
     \n\
     Experiments:\n\
     \x20 vec-grow-vs-reserve      push into empty Vec vs with_capacity\n\
     \x20 strings-per-row-vs-arena one String per row vs one arena buffer\n\
     \x20 leak-registry-demo       forgotten vs dropped values\n\
     \x20 free-pattern-retention   allocate N, free every other, measure\n\
     \n\
     Notes:\n\
     \x20 - Allocation counts are deterministic; wall time is context only.\n\
     \x20 - Counters include harness noise; each experiment states it.\n\
     \x20 - The registry is a workflow prototype, not a heap profiler.\n"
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
    let (vec_n, strings_n, blocks, block_bytes) = if opts.quick {
        (100_000, 2_000, 512, 1_024)
    } else {
        (1_000_000, 10_000, 2_048, 4_096)
    };

    println!(
        "memory-lab: {} logical CPU(s) · {} mode\n",
        report::build_meta(vec![]).logical_cpus,
        if opts.quick { "quick" } else { "full" }
    );

    let results: Vec<ExperimentResult> = vec![
        experiments::vec_strategies(vec_n),
        experiments::string_batch(strings_n),
        experiments::leak_demo(),
        experiments::retention_pattern(blocks, block_bytes),
    ];

    for r in &results {
        println!("■ {} ", r.name);
        println!("  hipótesis: {}", r.hypothesis);
        for metric in &r.measured {
            println!(
                "    {:<24} {:>14.3} {}",
                metric.key, metric.value, metric.unit
            );
        }
        for note in &r.notes {
            println!("  nota: {note}");
        }
        println!();
    }

    // Headline verdicts, computed from the measured numbers.
    if let (Some(grow), Some(reserve)) = (
        results[0].metric("grow_allocs"),
        results[0].metric("reserve_allocs"),
    ) {
        println!(
            "resultado: reserve {reserve:.0} allocs vs grow {grow:.0} allocs → {}",
            if reserve < grow {
                "CONFIRMADO"
            } else {
                "NO CONFIRMADO"
            }
        );
    }
    if let (Some(per_row), Some(arena)) = (
        results[1].metric("string_allocs"),
        results[1].metric("arena_allocs"),
    ) {
        println!(
            "resultado: arena {arena:.0} allocs vs per-row {per_row:.0} allocs → {}",
            if arena < per_row / 2.0 {
                "CONFIRMADO"
            } else {
                "NO CONFIRMADO"
            }
        );
    }
    if let Some(ratio) = results[3].metric("retained_ratio") {
        println!(
            "resultado: retención {ratio:.3} (esperado ≈1.0 con free de cada 2 bloques) → {}",
            if (0.85..=1.15).contains(&ratio) {
                "COMO SE ESPERABA"
            } else {
                "REVISAR (ruido o supuesto erróneo)"
            }
        );
    }

    let failed = corex_memory_lab::counting::snapshot().failed;
    if failed > 0 {
        println!("\n⚠ {failed} allocación(es) fallida(s) durante la corrida");
    }

    if let Some(path) = &opts.json {
        let rep = build_report(
            vec![
                format!("mode={}", if opts.quick { "quick" } else { "full" }),
                "counts include harness noise".to_string(),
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
}
