//! CORE-X · Bloque H — Windows Systems Research Lab.
//!
//! Dos experimentos con las APIs reales de Windows:
//!
//! * **H1 · timers** — latencia real de `Sleep` vs waitable timers con y sin
//!   `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`, para 1/2/5/10/15 ms.
//! * **H2 · QoS** — throughput de un bucle de CPU con EcoQoS
//!   (power throttling), `THREAD_PRIORITY_IDLE` y
//!   `THREAD_PRIORITY_BELOW_NORMAL`, con dos controles `normal` (antes y
//!   después) para detectar deriva.
//!
//! Uso:
//! ```text
//! corex-windows-lab [--json PATH] [--timer-reps N] [--qos-reps N]
//!                    [--qos-target-ms N] [--quick]
//! ```

mod qos;
mod report;
mod stats;
mod timer;

use std::path::PathBuf;

struct Options {
    json: Option<PathBuf>,
    timer_reps: usize,
    qos_reps: usize,
    qos_target_ms: f64,
}

fn parse_args() -> Options {
    let mut json = None;
    let mut timer_reps = 30usize;
    let mut qos_reps = 5usize;
    let mut qos_target_ms: f64 = 250.0;
    let mut quick = false;

    let mut args = std::env::args().skip(1);
    while let Some(arg) = args.next() {
        match arg.as_str() {
            "--json" => json = args.next().map(PathBuf::from),
            "--timer-reps" => {
                timer_reps = args
                    .next()
                    .and_then(|v| v.parse().ok())
                    .filter(|&n| n > 0)
                    .unwrap_or(timer_reps)
            }
            "--qos-reps" => {
                qos_reps = args
                    .next()
                    .and_then(|v| v.parse().ok())
                    .filter(|&n| n > 0)
                    .unwrap_or(qos_reps)
            }
            "--qos-target-ms" => {
                qos_target_ms = args
                    .next()
                    .and_then(|v| v.parse().ok())
                    .filter(|&v| v > 0.0)
                    .unwrap_or(qos_target_ms)
            }
            "--quick" => quick = true,
            _ => {}
        }
    }
    if quick {
        timer_reps = timer_reps.min(8);
        qos_reps = qos_reps.min(3);
        qos_target_ms = qos_target_ms.min(60.0);
    }
    Options {
        json,
        timer_reps,
        qos_reps,
        qos_target_ms,
    }
}

fn print_timers(results: &[timer::TimerResult]) {
    println!("\nH1 · precisión de timers (reps por celda)");
    println!(
        "{:<13} {:>9} {:>9} {:>9} {:>8} {:>7} {:>8} {:>9}",
        "metodo", "pedido", "mediana", "p95", "jitter", "cv%", "error", "pasado%"
    );
    println!("{}", "-".repeat(80));
    for r in results {
        if r.samples_ms.is_empty() {
            println!(
                "{:<13} {:>9}  NO DISPONIBLE en este SO",
                r.method, r.requested_ms
            );
            continue;
        }
        println!(
            "{:<13} {:>8}ms {:>8.1} {:>8.1} {:>7.1} {:>6.1} {:>+7.1} {:>8.0}",
            r.method,
            r.requested_ms,
            r.median_ms,
            r.p95_ms,
            r.jitter_ms,
            r.cv_percent,
            r.error_ms,
            r.overslept_percent
        );
    }
    println!("  (jitter = desv. estándar · cv% = estabilidad de la serie · error = media − pedido · pasado% = >pedido+1ms)");
}

fn print_qos(results: &[qos::QosResult]) {
    println!("\nH2 · throughput con QoS (Mops = millones de iteraciones/s)");
    println!(
        "{:<16} {:>10} {:>10} {:>7} {:>22}",
        "modo", "Mops", "relativo", "cv%", "estado"
    );
    println!("{}", "-".repeat(70));
    for r in results {
        if !r.applied_ok {
            println!(
                "{:<16} {:>10} {:>10} {:>7}  NO APLICADO: {}",
                r.name,
                "-",
                "-",
                "-",
                r.error.as_deref().unwrap_or("desconocido")
            );
            continue;
        }
        println!(
            "{:<16} {:>10.2} {:>9.1}% {:>6.1}  ok",
            r.name, r.throughput_mops, r.relative_percent, r.cv_percent
        );
    }
}

fn drift_check(results: &[qos::QosResult]) -> Option<(f64, f64)> {
    let first = results.iter().find(|r| r.name == "normal")?;
    let last = results.iter().find(|r| r.name == "normal-restore")?;
    if first.applied_ok && last.applied_ok && first.throughput_mops > 0.0 {
        Some((first.throughput_mops, last.throughput_mops))
    } else {
        None
    }
}

fn main() {
    let options = parse_args();

    let hires = timer::high_resolution_timer_available();
    let eco = qos::eco_probe();

    println!(
        "windows-lab: timer_reps={}, qos_reps={}, qos_target_ms={}{}",
        options.timer_reps,
        options.qos_reps,
        options.qos_target_ms,
        if options.json.is_some() {
            " (con json)"
        } else {
            ""
        }
    );
    println!("so: high-resolution timer = {hires} · EcoQoS/power throttling = {eco}");

    // H1
    let intervals = [1u64, 2, 5, 10, 15];
    let timer_results = timer::run(options.timer_reps, &intervals);
    print_timers(&timer_results);

    // H2
    let rounds = qos::calibrated_rounds(options.qos_target_ms);
    println!("\ncalibración: {rounds} dobleces por corrida");
    let qos_results = qos::run(rounds, options.qos_reps);
    print_qos(&qos_results);

    // Control de deriva: los dos `normal` deben coincidir dentro del ruido.
    match drift_check(&qos_results) {
        Some((first, last)) => {
            let delta = ((last / first) - 1.0) * 100.0;
            let verdict = if delta.abs() <= 5.0 {
                "SIN DERIVA (los dos controles coinciden)"
            } else {
                "DERIVA DETECTADA — tratar los porcentajes con cautela"
            };
            println!("\ncontrol de deriva: normal={first:.2} vs normal-restore={last:.2} → {delta:+.1}% — {verdict}");
        }
        None => println!("\ncontrol de deriva: no se pudo evaluar"),
    }

    // Evidencia
    let mut notes = report::default_notes();
    match drift_check(&qos_results) {
        Some((first, last)) => {
            let delta = ((last / first) - 1.0) * 100.0;
            notes.push(format!(
                "Deriva entre los dos controles normal: {delta:+.1}%."
            ));
        }
        None => notes.push("Control de deriva no disponible.".to_string()),
    }

    let document = report::Report {
        schema: "corex-windows-lab/1",
        os: report::os_info(eco, hires),
        timer_reps: options.timer_reps,
        timers: timer_results
            .iter()
            .map(|r| report::TimerEntry {
                method: r.method.to_string(),
                requested_ms: r.requested_ms,
                samples: r.samples_ms.len(),
                median_ms: (r.median_ms * 100.0).round() / 100.0,
                p95_ms: (r.p95_ms * 100.0).round() / 100.0,
                jitter_ms: (r.jitter_ms * 100.0).round() / 100.0,
                cv_percent: (r.cv_percent * 10.0).round() / 10.0,
                error_ms: (r.error_ms * 100.0).round() / 100.0,
                overslept_percent: (r.overslept_percent * 10.0).round() / 10.0,
            })
            .collect(),
        qos_rounds: rounds,
        qos_reps: options.qos_reps,
        qos: qos_results
            .iter()
            .map(|r| report::QosEntry {
                name: r.name.to_string(),
                applied_ok: r.applied_ok,
                error: r.error.clone(),
                throughput_mops: (r.throughput_mops * 100.0).round() / 100.0,
                relative_percent: (r.relative_percent * 10.0).round() / 10.0,
                cv_percent: (r.cv_percent * 10.0).round() / 10.0,
            })
            .collect(),
        notes,
    };

    let json = document.to_pretty_json();
    if !report::schema_is_valid(&json) {
        eprintln!("el JSON generado no cumple el schema");
        std::process::exit(1);
    }
    if let Some(path) = &options.json {
        if let Err(e) = std::fs::write(path, &json) {
            eprintln!("no se pudo escribir {}: {e}", path.display());
            std::process::exit(1);
        }
        println!("\njson: {}", path.display());
    } else {
        println!("\n{json}");
    }
}
