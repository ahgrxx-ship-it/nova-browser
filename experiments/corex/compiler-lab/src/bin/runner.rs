//! Compiler Lab — compila el workload con distintas configuraciones de
//! compilación y mide tamaño, tiempo de build y tiempo de ejecución.
//!
//! Configuraciones (todas en `--release`, todas con `--locked`):
//!
//! | name        | flags                                            |
//! |-------------|--------------------------------------------------|
//! | baseline    | valores por defecto de Cargo (LTO off, CGU 16)   |
//! | lto-thin    | `CARGO_PROFILE_RELEASE_LTO=thin`                 |
//! | lto-fat     | `CARGO_PROFILE_RELEASE_LTO=fat`                  |
//! | cgu1        | `CARGO_PROFILE_RELEASE_CODEGEN_UNITS=1`          |
//! | thin-cgu1   | ambos                                            |
//! | pgo         | `-Cprofile-generate` + workload + `-Cprofile-use`|
//!
//! Cada configuración usa su propio `--target-dir`, así que todo build es
//! limpio por construcción (sin reutilización de artefactos entre configs).
//!
//! Uso:
//! ```text
//! corex-runner [--runs N] [--entries N] [--json PATH] [--only NAME]
//! ```

use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::Instant;

const SCHEMA: &str = "corex-compiler-lab/1";
const BIN: &str = "corex-workload";

#[derive(Clone, Copy)]
struct Config {
    name: &'static str,
    lto: Option<&'static str>,
    codegen_units: Option<u32>,
    /// Si es true, se compila en dos pasadas: instrumentar, ejecutar el
    /// workload para generar el perfil, y recompilar con `-Cprofile-use`.
    pgo: bool,
}

const CONFIGS: &[Config] = &[
    Config {
        name: "baseline",
        lto: None,
        codegen_units: None,
        pgo: false,
    },
    Config {
        name: "lto-thin",
        lto: Some("thin"),
        codegen_units: None,
        pgo: false,
    },
    Config {
        name: "lto-fat",
        lto: Some("fat"),
        codegen_units: None,
        pgo: false,
    },
    Config {
        name: "cgu1",
        lto: None,
        codegen_units: Some(1),
        pgo: false,
    },
    Config {
        name: "thin-cgu1",
        lto: Some("thin"),
        codegen_units: Some(1),
        pgo: false,
    },
    Config {
        name: "pgo",
        lto: None,
        codegen_units: None,
        pgo: true,
    },
];

#[derive(Debug)]
struct Measurement {
    name: String,
    build_ms: u128,
    size_bytes: u64,
    runs_ms: Vec<u128>,
    median_ms: f64,
    cv_percent: f64,
    checksum: String,
    error: Option<String>,
}

fn median(values: &[u128]) -> f64 {
    if values.is_empty() {
        return 0.0;
    }
    let mut sorted = values.to_vec();
    sorted.sort_unstable();
    let n = sorted.len();
    if n % 2 == 1 {
        sorted[n / 2] as f64
    } else {
        (sorted[n / 2 - 1] + sorted[n / 2]) as f64 / 2.0
    }
}

fn cv_percent(values: &[u128]) -> f64 {
    let n = values.len();
    if n < 2 {
        return 0.0;
    }
    let mean = values.iter().sum::<u128>() as f64 / n as f64;
    if mean == 0.0 {
        return 0.0;
    }
    let variance = values
        .iter()
        .map(|&v| {
            let d = v as f64 - mean;
            d * d
        })
        .sum::<f64>()
        / (n - 1) as f64;
    variance.sqrt() / mean * 100.0
}

/// Extrae `checksum=<hex>` de la salida del workload.
fn parse_checksum(stdout: &str) -> Option<String> {
    let rest = stdout.split("checksum=").nth(1)?;
    let hex: String = rest.chars().take_while(|c| c.is_ascii_hexdigit()).collect();
    if hex.len() == 16 {
        Some(hex)
    } else {
        None
    }
}

fn manifest_path() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("Cargo.toml")
}

fn exe_path(target_dir: &Path) -> PathBuf {
    target_dir.join("release").join(format!("{BIN}.exe"))
}

/// Ejecuta `cargo build` para una configuración/fase y devuelve la duración.
fn cargo_build(
    config: &Config,
    phase: &str,
    target_dir: &Path,
    pgo_dir: Option<&Path>,
) -> Result<u128, String> {
    let manifest = manifest_path();
    let mut cmd = Command::new("cargo");
    cmd.args([
        "build",
        "--release",
        "--locked",
        "--bin",
        BIN,
        "--manifest-path",
        manifest.to_str().ok_or("manifest path not utf-8")?,
        "--target-dir",
        target_dir.to_str().ok_or("target dir not utf-8")?,
    ]);
    if let Some(lto) = config.lto {
        cmd.env("CARGO_PROFILE_RELEASE_LTO", lto);
    }
    if let Some(cgu) = config.codegen_units {
        cmd.env("CARGO_PROFILE_RELEASE_CODEGEN_UNITS", cgu.to_string());
    }
    match phase {
        "instrument" => {
            let dir = pgo_dir.ok_or("pgo dir missing")?;
            cmd.env("RUSTFLAGS", format!("-Cprofile-generate={}", dir.display()));
        }
        "use" => {
            let dir = pgo_dir.ok_or("pgo dir missing")?;
            cmd.env("RUSTFLAGS", format!("-Cprofile-use={}", dir.display()));
        }
        _ => {}
    }
    let started = Instant::now();
    let output = cmd.output().map_err(|e| format!("spawn cargo: {e}"))?;
    if !output.status.success() {
        return Err(format!(
            "cargo {} failed:\n{}",
            phase,
            String::from_utf8_lossy(&output.stderr)
        ));
    }
    Ok(started.elapsed().as_millis())
}

/// Ejecuta el workload una vez y devuelve (duración_ms, checksum).
fn run_once(exe: &Path, entries: u64, cwd: Option<&Path>) -> Result<(u128, String), String> {
    let mut cmd = Command::new(exe);
    cmd.arg(entries.to_string());
    if let Some(dir) = cwd {
        cmd.current_dir(dir);
    }
    let started = Instant::now();
    let output = cmd.output().map_err(|e| format!("spawn workload: {e}"))?;
    let elapsed = started.elapsed().as_millis();
    if !output.status.success() {
        return Err(format!(
            "workload failed:\n{}",
            String::from_utf8_lossy(&output.stderr)
        ));
    }
    let stdout = String::from_utf8_lossy(&output.stdout);
    let checksum = parse_checksum(&stdout).ok_or_else(|| format!("no checksum in: {stdout}"))?;
    Ok((elapsed, checksum))
}

fn measure_config(config: &Config, entries: u64, runs: usize) -> Measurement {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"));
    let target_dir = root.join("target").join(format!("corex-{}", config.name));
    let pgo_dir = root
        .join("target")
        .join(format!("corex-pgo-data-{}", config.name));
    let exe = exe_path(&target_dir);

    let mut build_ms = 0u128;
    if config.pgo {
        // Fase 1: instrumentar y generar el perfil con una pasada real.
        match cargo_build(config, "instrument", &target_dir, Some(&pgo_dir)) {
            Ok(ms) => {
                build_ms += ms;
                if let Err(e) = run_once(&exe, entries, Some(&pgo_dir)) {
                    return failed(config.name, build_ms, e);
                }
                // Fase 2: recompilar usando el perfil recogido.
                match cargo_build(config, "use", &target_dir, Some(&pgo_dir)) {
                    Ok(ms) => build_ms += ms,
                    Err(e) => return failed(config.name, build_ms, e),
                }
            }
            Err(e) => return failed(config.name, build_ms, e),
        }
    } else {
        match cargo_build(config, "plain", &target_dir, None) {
            Ok(ms) => build_ms = ms,
            Err(e) => return failed(config.name, build_ms, e),
        }
    }

    let size_bytes = match std::fs::metadata(&exe) {
        Ok(m) => m.len(),
        Err(e) => return failed(config.name, build_ms, format!("exe metadata: {e}")),
    };

    // Warmup (no se registra) y luego las corridas medidas.
    let warmup = run_once(&exe, entries, None);
    if let Err(e) = warmup {
        return failed(config.name, build_ms, e);
    }
    let mut runs_ms = Vec::new();
    let mut checksum = String::new();
    for _ in 0..runs {
        match run_once(&exe, entries, None) {
            Ok((ms, sum)) => {
                if checksum.is_empty() {
                    checksum = sum;
                } else if checksum != sum {
                    return failed(
                        config.name,
                        build_ms,
                        format!("checksum mismatch: {checksum} vs {sum}"),
                    );
                }
                runs_ms.push(ms);
            }
            Err(e) => return failed(config.name, build_ms, e),
        }
    }

    Measurement {
        name: config.name.to_string(),
        build_ms,
        size_bytes,
        median_ms: median(&runs_ms),
        cv_percent: cv_percent(&runs_ms),
        checksum,
        runs_ms,
        error: None,
    }
}

fn failed(name: &str, build_ms: u128, error: String) -> Measurement {
    Measurement {
        name: name.to_string(),
        build_ms,
        size_bytes: 0,
        runs_ms: Vec::new(),
        median_ms: 0.0,
        cv_percent: 0.0,
        checksum: String::new(),
        error: Some(error),
    }
}

fn print_table(results: &[Measurement]) {
    let base = results.iter().find(|m| m.name == "baseline");
    println!();
    println!(
        "{:<10} {:>9} {:>10} {:>9} {:>7} {:>8}% {:>9}%",
        "config", "build_ms", "size", "median_ms", "cv", "d_size", "d_runtime"
    );
    println!("{}", "-".repeat(74));
    for m in results {
        if let Some(err) = &m.error {
            println!(
                "{:<10} {:>9}  FAILED: {}",
                m.name,
                m.build_ms,
                first_line(err)
            );
            continue;
        }
        let (d_size, d_runtime) = match base {
            Some(b) if b.name != m.name && b.size_bytes > 0 && b.median_ms > 0.0 => (
                (m.size_bytes as f64 / b.size_bytes as f64 - 1.0) * 100.0,
                (m.median_ms / b.median_ms - 1.0) * 100.0,
            ),
            _ => (0.0, 0.0),
        };
        println!(
            "{:<10} {:>9} {:>10} {:>9.1} {:>7.1} {:>8.1}% {:>10.1}%",
            m.name,
            m.build_ms,
            human_size(m.size_bytes),
            m.median_ms,
            m.cv_percent,
            d_size,
            d_runtime
        );
    }
    println!();
}

fn first_line(text: &str) -> String {
    text.lines().next().unwrap_or("").to_string()
}

fn human_size(bytes: u64) -> String {
    if bytes >= 1024 * 1024 {
        format!("{:.1} MiB", bytes as f64 / (1024.0 * 1024.0))
    } else {
        format!("{:.1} KiB", bytes as f64 / 1024.0)
    }
}

fn to_json(results: &[Measurement], entries: u64, runs: usize) -> String {
    let mut out = String::new();
    out.push_str("{\n");
    out.push_str(&format!("  \"schema\": \"{SCHEMA}\",\n"));
    out.push_str(&format!("  \"entries\": {entries},\n"));
    out.push_str(&format!("  \"runs_per_config\": {runs},\n"));
    out.push_str("  \"results\": [\n");
    for (i, m) in results.iter().enumerate() {
        out.push_str("    {\n");
        out.push_str(&format!("      \"name\": \"{}\",\n", m.name));
        out.push_str(&format!("      \"build_ms\": {},\n", m.build_ms));
        out.push_str(&format!("      \"size_bytes\": {},\n", m.size_bytes));
        let runs_str = m
            .runs_ms
            .iter()
            .map(|v| v.to_string())
            .collect::<Vec<_>>()
            .join(", ");
        out.push_str(&format!("      \"runs_ms\": [{runs_str}],\n"));
        out.push_str(&format!("      \"median_ms\": {:.1},\n", m.median_ms));
        out.push_str(&format!("      \"cv_percent\": {:.1},\n", m.cv_percent));
        out.push_str(&format!("      \"checksum\": \"{}\",\n", m.checksum));
        match &m.error {
            Some(e) => out.push_str(&format!(
                "      \"error\": \"{}\"\n",
                e.replace('\\', "\\\\")
                    .replace('"', "\\\"")
                    .replace('\n', "\\n")
            )),
            None => out.push_str("      \"error\": null\n"),
        }
        out.push_str("    }");
        if i + 1 < results.len() {
            out.push(',');
        }
        out.push('\n');
    }
    out.push_str("  ]\n}\n");
    out
}

fn parse_args() -> (usize, u64, Option<String>, Option<String>) {
    let mut runs = 7usize;
    let mut entries = 50_000u64;
    let mut json = None;
    let mut only = None;
    let mut args = std::env::args().skip(1);
    while let Some(arg) = args.next() {
        match arg.as_str() {
            "--runs" => runs = args.next().and_then(|v| v.parse().ok()).unwrap_or(runs),
            "--entries" => entries = args.next().and_then(|v| v.parse().ok()).unwrap_or(entries),
            "--json" => json = args.next(),
            "--only" => only = args.next(),
            _ => {}
        }
    }
    (runs, entries, json, only)
}

fn main() {
    let (runs, entries, json_path, only) = parse_args();
    let selected: Vec<Config> = CONFIGS
        .iter()
        .copied()
        .filter(|c| only.as_deref().is_none_or(|name| name == c.name))
        .collect();

    println!(
        "compiler-lab: {} configuracion(es), entries={entries}, runs={runs} (warmup descartado)",
        selected.len()
    );

    let mut results = Vec::new();
    for config in &selected {
        print!("\n>> {} ... ", config.name);
        let _ = std::io::Write::flush(&mut std::io::stdout());
        let m = measure_config(config, entries, runs);
        match &m.error {
            Some(e) => println!("FAILED ({})", first_line(e)),
            None => println!(
                "ok (build {} ms, {}, median {:.1} ms, cv {:.1}%)",
                m.build_ms,
                human_size(m.size_bytes),
                m.median_ms,
                m.cv_percent
            ),
        }
        results.push(m);
    }

    print_table(&results);

    // Los checksums deben ser idénticos entre configuraciones: es la
    // comprobación de que ninguna cambió el comportamiento.
    let sums: Vec<&str> = results
        .iter()
        .filter(|m| m.error.is_none())
        .map(|m| m.checksum.as_str())
        .collect();
    let consistent = sums.windows(2).all(|w| w[0] == w[1]);
    println!(
        "checksum: {} configuracion(es) validas, {}",
        sums.len(),
        if consistent {
            "TODAS IDENTICALES (ninguna cambio el comportamiento)"
        } else {
            "DISCREPANCIAS — el experimento es invalido"
        }
    );
    if !consistent {
        for m in &results {
            if m.error.is_none() {
                println!("  {} -> {}", m.name, m.checksum);
            }
        }
    }

    if let Some(path) = json_path {
        match std::fs::write(&path, to_json(&results, entries, runs)) {
            Ok(()) => println!("json: {path}"),
            Err(e) => eprintln!("no se pudo escribir {path}: {e}"),
        }
    }

    let any_failed = results.iter().any(|m| m.error.is_some());
    if any_failed || !consistent {
        std::process::exit(1);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn sample(values: &[u128]) -> Vec<u128> {
        values.to_vec()
    }

    #[test]
    fn median_of_odd_and_even() {
        assert_eq!(median(&sample(&[3, 1, 2])), 2.0);
        assert_eq!(median(&sample(&[4, 1, 2, 3])), 2.5);
        assert_eq!(median(&[]), 0.0);
    }

    #[test]
    fn cv_is_zero_for_constant_and_positive_otherwise() {
        assert_eq!(cv_percent(&sample(&[10, 10, 10])), 0.0);
        assert!(cv_percent(&sample(&[10, 12])) > 0.0);
        assert_eq!(cv_percent(&sample(&[10])), 0.0);
    }

    #[test]
    fn checksum_parses_from_workload_line() {
        let line = "checksum=deadbeef12345678 entries=10 omnibox_ok=5 ms=3\n";
        assert_eq!(parse_checksum(line).as_deref(), Some("deadbeef12345678"));
        assert_eq!(parse_checksum("sin marca"), None);
        assert_eq!(parse_checksum("checksum=corto"), None);
    }

    #[test]
    fn human_size_uses_binary_units() {
        assert_eq!(human_size(2048), "2.0 KiB");
        assert_eq!(human_size(3 * 1024 * 1024), "3.0 MiB");
    }

    #[test]
    fn configs_are_named_and_unique() {
        let mut names: Vec<&str> = CONFIGS.iter().map(|c| c.name).collect();
        let before = names.len();
        names.sort_unstable();
        names.dedup();
        assert_eq!(names.len(), before, "nombres duplicados");
        assert!(names.contains(&"baseline"), "falta baseline");
        assert!(names.contains(&"pgo"), "falta pgo");
    }

    #[test]
    fn json_escapes_errors_and_keeps_schema() {
        let m = failed("x", 12, "linea \"rara\"\ny otra".to_string());
        let json = to_json(&[m], 10, 3);
        assert!(json.contains(SCHEMA));
        assert!(json.contains("\"error\":"));
        // Las comillas del error deben venir escapadas y el salto de línea,
        // convertido en la secuencia \n (dos caracteres), nunca en un salto
        // crudo que rompería el JSON.
        assert!(
            json.contains("\\\"rara\\\""),
            "comillas sin escapar: {json}"
        );
        assert!(!json.contains("rara\"\ny"), "salto de linea crudo: {json}");
        assert!(json.contains("\\ny otra"), "salto sin escapar: {json}");
    }
}
