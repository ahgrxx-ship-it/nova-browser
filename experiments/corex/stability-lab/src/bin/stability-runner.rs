//! Runner nativo del Stability Lab: ejecuta ciclos de trabajo reales con
//! el allocator contador y comprueba que `live_bytes` vuelve al baseline.
//! Evidencia: `docs/corex/evidence/stability-lab-report.json`.
//!
//! Uso: `stability-runner [--cycles N] [--row-cycles N] [--json PATH]`

use std::time::Instant;

use corex_stability_lab::{omnibox_cycles, row_churn_cycles, snapshot, tabs_policy_cycles};
use serde::Serialize;

#[derive(Debug, Serialize)]
struct Report {
    schema: &'static str,
    cycles: Cycles,
    baseline_live_bytes: u64,
    after_live_bytes: u64,
    live_delta_bytes: i64,
    allocs: u64,
    deallocs: u64,
    peak_live_bytes: u64,
    elapsed_ms: u128,
    verdict: &'static str,
    reasons: Vec<String>,
    notes: Vec<String>,
}

#[derive(Debug, Serialize)]
struct Cycles {
    omnibox: u64,
    tabs_policy: u64,
    row_churn: u64,
    omnibox_ok: u64,
    omnibox_err: u64,
    policy_decisions: u64,
    policy_violations: u64,
    row_bytes: usize,
}

fn main() {
    let mut cycles = 20_000u64;
    let mut row_cycles = 5_000u64;
    let mut json: Option<std::path::PathBuf> = None;

    let mut args = std::env::args().skip(1);
    while let Some(arg) = args.next() {
        match arg.as_str() {
            "--cycles" => {
                cycles = args
                    .next()
                    .and_then(|v| v.parse().ok())
                    .filter(|&n| n > 0)
                    .unwrap_or(cycles)
            }
            "--row-cycles" => {
                row_cycles = args
                    .next()
                    .and_then(|v| v.parse().ok())
                    .filter(|&n| n > 0)
                    .unwrap_or(row_cycles)
            }
            "--json" => json = args.next().map(std::path::PathBuf::from),
            "--help" | "-h" => {
                println!("uso: stability-runner [--cycles N] [--row-cycles N] [--json PATH]");
                return;
            }
            other => {
                eprintln!("flag desconocido: {other}");
                std::process::exit(2);
            }
        }
    }

    println!("stability-runner: cycles={cycles}, row_cycles={row_cycles} (allocator contador)");

    // Warmup: las primeras corridas llenan cachés internas; el baseline se
    // toma después de que el proceso haya estabilizado su heap.
    omnibox_cycles(1_000);
    let _ = tabs_policy_cycles(50);
    let _ = row_churn_cycles(200);

    // ---- Zona de medición: sin allocations propias entre baseline y after.
    let started = Instant::now();
    let baseline = snapshot();
    let (ok, err) = omnibox_cycles(cycles);
    let (decisions, violations) = tabs_policy_cycles(cycles / 4);
    let row_bytes = row_churn_cycles(row_cycles);
    let after = snapshot();
    let elapsed_ms = started.elapsed().as_millis();
    // ---- Fin de la zona de medición.

    let delta = after.live_bytes as i64 - baseline.live_bytes as i64;
    let mut reasons = Vec::new();
    if delta == 0 {
        reasons.push(format!(
            "live_bytes vuelve exactamente al baseline tras {} ciclos",
            cycles + cycles / 4 + row_cycles
        ));
    } else {
        reasons.push(format!("live_bytes creció {delta} bytes (fuga)"));
    }
    if violations == 0 {
        reasons.push("0 violaciones de protección de pestañas".into());
    } else {
        reasons.push(format!(
            "{violations} pestañas con datos sin guardar suspendidas"
        ));
    }
    if ok == 0 || err == 0 {
        reasons.push("el omnibox no cubrió ambos caminos".into());
    }
    let verdict = if delta == 0 && violations == 0 && ok > 0 && err > 0 {
        "PASS"
    } else {
        "FAIL"
    };

    let report = Report {
        schema: "corex-stability-lab/1",
        cycles: Cycles {
            omnibox: cycles,
            tabs_policy: cycles / 4,
            row_churn: row_cycles,
            omnibox_ok: ok,
            omnibox_err: err,
            policy_decisions: decisions,
            policy_violations: violations,
            row_bytes,
        },
        baseline_live_bytes: baseline.live_bytes,
        after_live_bytes: after.live_bytes,
        live_delta_bytes: delta,
        allocs: after.allocs - baseline.allocs,
        deallocs: after.deallocs - baseline.deallocs,
        peak_live_bytes: after.peak_live_bytes,
        elapsed_ms,
        verdict,
        reasons,
        notes: vec![
            "Medición con allocator contador propio (no working set del \
             SO): mide el heap lógico del proceso, exacto por diseño."
                .to_string(),
            "El test harness de Rust aloca durante la corrida; por eso el \
             baseline se toma tras el warmup y en la misma hebra que los \
             ciclos."
                .to_string(),
            "Bajo Miri este runner no se usa: la verificación la hace el \
             detector de fugas integrado de Miri (ver informe)."
                .to_string(),
        ],
    };

    let json_text = serde_json::to_string_pretty(&report).expect("reporte serializable");
    println!("veredicto: {verdict}");
    for reason in &report.reasons {
        println!("  · {reason}");
    }
    println!(
        "  baseline={} B, after={} B, delta={delta} B, allocs={}, deallocs={}",
        report.baseline_live_bytes, report.after_live_bytes, report.allocs, report.deallocs
    );

    if let Some(path) = &json {
        if let Err(e) = std::fs::write(path, &json_text) {
            eprintln!("no se pudo escribir {}: {e}", path.display());
            std::process::exit(1);
        }
        println!("json: {}", path.display());
    }

    if verdict != "PASS" {
        std::process::exit(1);
    }
}
