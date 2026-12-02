//! CORE-X · Stress Engine — carga sostenida sobre código real de
//! `nort-browser` con monitor de salud del proceso (working set, bytes
//! privados, handles) y veredicto con umbrales testeados.
//!
//! Uso:
//! ```text
//! corex-stress [--scenario all|omnibox-flood|tabs-policy|alloc-churn|thread-churn]
//!              [--duration-sec N] [--threads N] [--window-ms N] [--json PATH]
//! ```

mod analysis;
mod health;
mod scenarios;

use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::time::{Duration, Instant};

use serde::Serialize;

use analysis::{degradation_percent, slope_per_sec, verdict, window_throughputs, Verdict};
use scenarios::{worker, Counters, Scenario};

#[derive(Debug, Clone)]
struct Options {
    scenarios: Vec<Scenario>,
    duration_sec: u64,
    threads: usize,
    window_ms: u64,
    json: Option<PathBuf>,
}

const DEFAULTS: Options = Options {
    scenarios: Vec::new(), // "all" se expande en parse_options
    duration_sec: 10,
    threads: 4,
    window_ms: 500,
    json: None,
};

fn parse_options(args: &[String]) -> Result<Options, String> {
    let mut options = DEFAULTS.clone();
    let mut scenario_arg = String::from("all");
    let mut iter = args.iter();
    while let Some(arg) = iter.next() {
        let mut value = || {
            iter.next()
                .cloned()
                .ok_or_else(|| format!("falta el valor de {arg}"))
        };
        match arg.as_str() {
            "--scenario" => scenario_arg = value()?,
            "--duration-sec" => {
                options.duration_sec = value()?
                    .parse()
                    .map_err(|_| "--duration-sec debe ser un entero".to_string())?;
                if options.duration_sec == 0 || options.duration_sec > 3600 {
                    return Err("--duration-sec debe estar entre 1 y 3600".into());
                }
            }
            "--threads" => {
                options.threads = value()?
                    .parse()
                    .map_err(|_| "--threads debe ser un entero".to_string())?;
                if options.threads == 0 || options.threads > 256 {
                    return Err("--threads debe estar entre 1 y 256".into());
                }
            }
            "--window-ms" => {
                options.window_ms = value()?
                    .parse()
                    .map_err(|_| "--window-ms debe ser un entero".to_string())?;
                if options.window_ms < 50 || options.window_ms > 60_000 {
                    return Err("--window-ms debe estar entre 50 y 60000".into());
                }
            }
            "--json" => options.json = Some(PathBuf::from(value()?)),
            "--help" | "-h" => return Err(String::new()), // el caller imprime uso
            other => return Err(format!("flag desconocido: {other}")),
        }
    }
    options.scenarios = if scenario_arg == "all" {
        Scenario::all().to_vec()
    } else {
        let scenario = Scenario::parse(&scenario_arg)
            .ok_or_else(|| format!("escenario desconocido: {scenario_arg}"))?;
        vec![scenario]
    };
    Ok(options)
}

#[derive(Debug, Serialize)]
struct ScenarioRun {
    scenario: String,
    duration_sec: u64,
    threads: usize,
    heap_growth_expected: bool,
    total_ops: u64,
    ok: u64,
    err: u64,
    ops_per_sec: f64,
    /// Ventana de throughput por segundo (orden cronológico).
    window_ops_per_sec: Vec<f64>,
    samples: usize,
    ws_first_bytes: u64,
    ws_last_bytes: u64,
    ws_growth_bytes: i64,
    ws_slope_bytes_per_sec: f64,
    private_last_bytes: u64,
    handles_first: u32,
    handles_last: u32,
    handle_growth: i64,
    degradation_percent: f64,
    verdict: Verdict,
}

#[derive(Debug, Serialize)]
struct Report {
    schema: &'static str,
    runs: Vec<ScenarioRun>,
    notes: Vec<String>,
}

fn round2(value: f64) -> f64 {
    (value * 100.0).round() / 100.0
}

fn run_scenario(scenario: Scenario, options: &Options) -> ScenarioRun {
    let counters = Arc::new(Counters::default());
    let stop = Arc::new(AtomicBool::new(false));
    let started = Instant::now();

    // Muestreador de salud.
    let window_ms = options.window_ms;
    let sampler_stop = Arc::new(AtomicBool::new(false));
    let samples = Arc::new(std::sync::Mutex::new(Vec::<health::Sample>::new()));
    let sampler = {
        let sampler_stop = sampler_stop.clone();
        let samples = samples.clone();
        let counters_for_sampler = counters.clone();
        std::thread::spawn(move || {
            while !sampler_stop.load(Ordering::Relaxed) {
                let ops_value = counters_for_sampler.ops.load(Ordering::Relaxed);
                if let Some(sample) = health::take_sample(&started, ops_value) {
                    if let Ok(mut guard) = samples.lock() {
                        guard.push(sample);
                    }
                }
                std::thread::sleep(Duration::from_millis(window_ms));
            }
        })
    };

    // Trabajadores.
    let mut workers = Vec::with_capacity(options.threads);
    for index in 0..options.threads as u64 {
        workers.push(std::thread::spawn({
            let stop = stop.clone();
            let counters = counters.clone();
            move || worker(scenario, stop, counters, index)
        }));
    }

    std::thread::sleep(Duration::from_secs(options.duration_sec));
    stop.store(true, Ordering::Relaxed);
    for handle in workers {
        let _ = handle.join();
    }
    sampler_stop.store(true, Ordering::Relaxed);
    let _ = sampler.join();

    let (total_ops, ok, err) = counters.snapshot();
    let elapsed = started.elapsed().as_secs_f64();
    let samples = Arc::try_unwrap(samples)
        .ok()
        .and_then(|m| m.into_inner().ok())
        .unwrap_or_default();

    let windows = window_throughputs(&samples);
    let degradation = degradation_percent(&windows);

    let ws_series: Vec<f64> = samples.iter().map(|s| s.working_set_bytes as f64).collect();
    let t_series: Vec<u128> = samples.iter().map(|s| s.t_ms).collect();
    let ws_slope = slope_per_sec(&t_series, &ws_series);
    let ws_first = samples.first().map(|s| s.working_set_bytes).unwrap_or(0);
    let ws_last = samples.last().map(|s| s.working_set_bytes).unwrap_or(0);
    let private_last = samples.last().map(|s| s.private_bytes).unwrap_or(0);
    let handles_first = samples.first().map(|s| s.handles).unwrap_or(0);
    let handles_last = samples.last().map(|s| s.handles).unwrap_or(0);

    let v = verdict(
        degradation,
        ws_last as i64 - ws_first as i64,
        ws_slope,
        handles_last as i64 - handles_first as i64,
        scenario.heap_growth_expected(),
    );

    ScenarioRun {
        scenario: scenario.name().to_string(),
        duration_sec: options.duration_sec,
        threads: options.threads,
        heap_growth_expected: scenario.heap_growth_expected(),
        total_ops,
        ok,
        err,
        ops_per_sec: round2(if elapsed > 0.0 {
            total_ops as f64 / elapsed
        } else {
            0.0
        }),
        window_ops_per_sec: windows.iter().map(|&w| round2(w)).collect(),
        samples: samples.len(),
        ws_first_bytes: ws_first,
        ws_last_bytes: ws_last,
        ws_growth_bytes: ws_last as i64 - ws_first as i64,
        ws_slope_bytes_per_sec: round2(ws_slope),
        private_last_bytes: private_last,
        handles_first,
        handles_last,
        handle_growth: handles_last as i64 - handles_first as i64,
        degradation_percent: round2(degradation),
        verdict: v,
    }
}

fn print_run(run: &ScenarioRun) {
    println!("\n{} · veredicto {:?}", run.scenario, run.verdict.level);
    println!(
        "  ops={:.0} · {:.0} ops/s · ok={} err={} · muestras={}",
        run.total_ops, run.ops_per_sec, run.ok, run.err, run.samples
    );
    println!(
        "  working set: {:.1} → {:.1} MiB (Δ{:+.1} MiB, pendiente {:.1} KiB/s)",
        run.ws_first_bytes as f64 / 1_048_576.0,
        run.ws_last_bytes as f64 / 1_048_576.0,
        run.ws_growth_bytes as f64 / 1_048_576.0,
        run.ws_slope_bytes_per_sec / 1024.0
    );
    println!(
        "  handles: {} → {} (Δ{:+}) · degradación {:.1}%",
        run.handles_first, run.handles_last, run.handle_growth, run.degradation_percent
    );
    for reason in &run.verdict.reasons {
        println!("  · {reason}");
    }
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let options = match parse_options(&args) {
        Ok(options) => options,
        Err(message) => {
            if !message.is_empty() {
                eprintln!("error: {message}");
            }
            eprintln!(
                "uso: corex-stress [--scenario all|omnibox-flood|tabs-policy|alloc-churn|thread-churn] \
                 [--duration-sec N] [--threads N] [--window-ms N] [--json PATH]"
            );
            std::process::exit(if message.is_empty() { 0 } else { 2 });
        }
    };

    println!(
        "stress-engine: {} escenario(s), duration={}s, threads={}, window={}ms",
        options.scenarios.len(),
        options.duration_sec,
        options.threads,
        options.window_ms
    );

    let mut runs = Vec::new();
    for &scenario in &options.scenarios {
        print!(">> {} ... ", scenario.name());
        let _ = std::io::Write::flush(&mut std::io::stdout());
        let run = run_scenario(scenario, &options);
        println!(
            "ok ({:.0} ops/s, veredicto {:?})",
            run.ops_per_sec, run.verdict.level
        );
        print_run(&run);
        runs.push(run);
    }

    let notes = vec![
        "alloc-churn espera crecimiento de heap (el allocator no devuelve \
         memoria al SO); las fugas precisas se miden en stability-lab con \
         un allocator contador."
            .to_string(),
        "Las mediciones se hicieron en una sesión compartida; la carga \
         externa puede mover throughput y working set."
            .to_string(),
        "Umbrales: FAIL = degradación >50% o handles +2000; SUSPECT = \
         degradación >20%, handles +500, o working set +16 MiB con \
         pendiente >512 KiB/s (si el escenario no espera crecimiento)."
            .to_string(),
    ];

    let report = Report {
        schema: "corex-stress-engine/1",
        runs,
        notes,
    };

    let json = serde_json::to_string_pretty(&report).expect("reporte serializable");
    if let Some(path) = &options.json {
        if let Err(e) = std::fs::write(path, &json) {
            eprintln!("no se pudo escribir {}: {e}", path.display());
            std::process::exit(1);
        }
        println!("\njson: {}", path.display());
    } else {
        println!("\n{json}");
    }

    let failed = report
        .runs
        .iter()
        .any(|r| r.verdict.level == analysis::VerdictLevel::Fail);
    if failed {
        eprintln!("\nveredicto global: FAIL (ver razones arriba)");
        std::process::exit(1);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn args(values: &[&str]) -> Vec<String> {
        values.iter().map(|s| s.to_string()).collect()
    }

    #[test]
    fn defaults_expand_all_scenarios() {
        let options = parse_options(&[]).unwrap();
        assert_eq!(options.scenarios.len(), 4);
        assert_eq!(options.duration_sec, 10);
        assert_eq!(options.threads, 4);
    }

    #[test]
    fn single_scenario_and_overrides() {
        let options = parse_options(&args(&[
            "--scenario",
            "alloc-churn",
            "--duration-sec",
            "3",
            "--threads",
            "2",
        ]))
        .unwrap();
        assert_eq!(options.scenarios.len(), 1);
        assert_eq!(options.scenarios[0].name(), "alloc-churn");
        assert_eq!(options.duration_sec, 3);
        assert_eq!(options.threads, 2);
    }

    #[test]
    fn rejects_bad_values() {
        assert!(parse_options(&args(&["--duration-sec", "0"])).is_err());
        assert!(parse_options(&args(&["--threads", "0"])).is_err());
        assert!(parse_options(&args(&["--window-ms", "10"])).is_err());
        assert!(parse_options(&args(&["--scenario", "nope"])).is_err());
        assert!(parse_options(&args(&["--json"])).is_err());
        assert!(parse_options(&args(&["--bogus"])).is_err());
    }

    #[test]
    fn report_carries_schema_and_reasons() {
        let report = Report {
            schema: "corex-stress-engine/1",
            runs: vec![],
            notes: vec!["nota".into()],
        };
        let json = serde_json::to_string(&report).unwrap();
        assert!(json.contains("corex-stress-engine/1"));
    }
}
