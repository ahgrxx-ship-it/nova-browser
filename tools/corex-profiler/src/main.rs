//! NORT CoreX Profiler — standalone diagnostics CLI.
//!
//! Modes:
//! - `snapshot`: one full collection, optional tree rendering, JSON/CSV.
//! - `watch`: repeated sampling with interval rates, incremental CSV and a
//!   JSON report written on exit (including clean Ctrl+C exits).

use corex_profiler::export::{self, CsvExport, Meta, Report, SampleBlock};
use corex_profiler::model::{self, Filter, ProcessSample};
use corex_profiler::platform::{self, CollectedProcess};
use corex_profiler::{tree, watch};
use std::time::{Duration, Instant};
use std::{env, process};

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
enum Mode {
    Snapshot,
    Watch,
}

struct Options {
    mode: Mode,
    pids: Vec<u32>,
    names: Vec<String>,
    print_tree: bool,
    json: Option<String>,
    csv: Option<String>,
    interval_ms: u32,
    duration_sec: u32,
    top: usize,
    with_windows: bool,
}

impl Default for Options {
    fn default() -> Self {
        Self {
            mode: Mode::Snapshot,
            pids: Vec::new(),
            names: Vec::new(),
            print_tree: false,
            json: None,
            csv: None,
            interval_ms: 1_000,
            duration_sec: 10,
            top: 0,
            with_windows: true,
        }
    }
}

fn usage() -> String {
    "NORT CoreX Profiler — low-overhead process diagnostics for Windows\n\
     \n\
     Usage:\n\
     \x20 corex-profiler snapshot [options]\n\
     \x20 corex-profiler watch     [options]\n\
     \n\
     Modes:\n\
     \x20 snapshot   Collect every process once and report.\n\
     \x20 watch       Sample repeatedly and report interval rates (CPU, I/O).\n\
     \n\
     Options:\n\
     \x20 --pid <n>           Include only this PID (repeatable).\n\
     \x20 --name <s>          Include processes whose name contains <s>\n\
     \x20                     case-insensitively (repeatable; OR with --pid).\n\
     \x20 --tree              Print the process tree instead of a table.\n\
     \x20 --json <path>       Write a JSON report.\n\
     \x20 --csv <path>        Write CSV (one row per process per sample;\n\
     \x20                     flushed after every sample, interrupt-safe).\n\
     \x20 --interval-ms <n>   Watch sample interval, min 50 (default 1000).\n\
     \x20 --duration-sec <n>  Watch duration, min 1 (default 10).\n\
     \x20 --top <n>           Watch: show the top N CPU processes per sample\n\
     \x20                     (default 0 = summary line only).\n\
     \x20 --no-windows        Skip per-process window enumeration (faster).\n\
     \x20 --help              Show this help.\n\
     \n\
     Notes:\n\
     \x20 - CPU% is normalized against total system capacity (Task-Manager\n\
     \x20   style): one fully busy core reads 100/ncpus percent.\n\
     \x20 - Processes are keyed by PID + creation time; recycled PIDs are\n\
     \x20   never merged across samples.\n\
     \x20 - Image paths have user profile roots redacted (%USERPROFILE%…).\n\
     \x20 - This tool is a standalone laboratory binary; it is not linked\n\
     \x20   into the NORT browser and adds no monitoring to it.\n"
        .to_string()
}

fn parse_args(args: &[String]) -> Result<Options, String> {
    let mut opts = Options::default();
    let mut i = 0;
    while i < args.len() {
        let arg = args[i].as_str();
        let value = |i: usize| -> Result<&String, String> {
            args.get(i + 1)
                .ok_or_else(|| format!("{arg} requires a value"))
        };
        // Flags that take a value consume the next argument too.
        let mut advance = 1;
        match arg {
            "snapshot" => opts.mode = Mode::Snapshot,
            "watch" => opts.mode = Mode::Watch,
            "--pid" => {
                let v = value(i)?;
                opts.pids.push(
                    v.parse::<u32>()
                        .map_err(|_| format!("invalid --pid: {v}"))?,
                );
                advance = 2;
            }
            "--name" => {
                opts.names.push(value(i)?.clone());
                advance = 2;
            }
            "--tree" => opts.print_tree = true,
            "--json" => {
                opts.json = Some(value(i)?.clone());
                advance = 2;
            }
            "--csv" => {
                opts.csv = Some(value(i)?.clone());
                advance = 2;
            }
            "--interval-ms" => {
                let v = value(i)?;
                let n: u32 = v
                    .parse()
                    .map_err(|_| format!("invalid --interval-ms: {v}"))?;
                if n < 50 {
                    return Err("--interval-ms must be >= 50".to_string());
                }
                opts.interval_ms = n;
                advance = 2;
            }
            "--duration-sec" => {
                let v = value(i)?;
                let n: u32 = v
                    .parse()
                    .map_err(|_| format!("invalid --duration-sec: {v}"))?;
                if n < 1 {
                    return Err("--duration-sec must be >= 1".to_string());
                }
                opts.duration_sec = n;
                advance = 2;
            }
            "--top" => {
                let v = value(i)?;
                opts.top = v.parse().map_err(|_| format!("invalid --top: {v}"))?;
                advance = 2;
            }
            "--no-windows" => opts.with_windows = false,
            other => return Err(format!("unknown argument: {other}")),
        }
        i += advance;
    }
    Ok(opts)
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 2 || matches!(args[1].as_str(), "--help" | "-h" | "help") {
        print!("{}", usage());
        return;
    }
    let opts = match parse_args(&args[1..]) {
        Ok(o) => o,
        Err(e) => {
            eprintln!("error: {e}\n");
            eprint!("{}", usage());
            process::exit(2);
        }
    };
    if let Err(e) = run(&opts) {
        eprintln!("error: {e}");
        process::exit(1);
    }
}

fn run(opts: &Options) -> Result<(), String> {
    match opts.mode {
        Mode::Snapshot => run_snapshot(opts),
        Mode::Watch => run_watch(opts),
    }
}

fn attach_windows(procs: &mut [CollectedProcess], enable: bool) {
    if !enable {
        return;
    }
    let counts = platform::collect_window_counts();
    for p in procs.iter_mut() {
        if let Some((visible, minimized)) = counts.get(&p.identity.pid) {
            p.metrics.windows_visible = *visible;
            p.metrics.windows_minimized = *minimized;
        }
    }
}

fn fill_lifetime(samples: &mut [ProcessSample], cpus: u32) {
    let now = model::now_filetime();
    for s in samples.iter_mut() {
        s.cpu_lifetime_pct = model::lifetime_cpu_pct(
            s.metrics.kernel_time_100ns,
            s.metrics.user_time_100ns,
            s.identity.creation_time_100ns,
            now,
            cpus,
        );
    }
}

fn make_meta(opts: &Options, cpus: u32) -> Meta {
    Meta {
        tool: "NORT CoreX Profiler".to_string(),
        tool_version: env!("CARGO_PKG_VERSION").to_string(),
        os_version: platform::os_version(),
        logical_cpus: cpus,
        interval_ms: (opts.mode == Mode::Watch).then_some(opts.interval_ms),
        duration_sec: (opts.mode == Mode::Watch).then_some(opts.duration_sec),
        self_pid: process::id(),
        paths_redacted: true,
    }
}

fn run_snapshot(opts: &Options) -> Result<(), String> {
    let start = Instant::now();
    let mut procs = platform::collect_processes()?;
    let collect_ms = start.elapsed().as_millis() as u64;
    attach_windows(&mut procs, opts.with_windows);

    let filter = Filter::new(opts.pids.clone(), opts.names.clone());
    let selected: Vec<CollectedProcess> = procs
        .into_iter()
        .filter(|p| filter.matches(&p.identity))
        .collect();

    let cpus = platform::logical_cpus();
    let mut samples: Vec<ProcessSample> = selected
        .iter()
        .map(|p| ProcessSample {
            identity: p.identity.clone(),
            metrics: p.metrics.clone(),
            cpu_kernel_pct: None,
            cpu_user_pct: None,
            cpu_lifetime_pct: None,
            io_read_bps: None,
            io_write_bps: None,
        })
        .collect();
    fill_lifetime(&mut samples, cpus);

    if opts.print_tree {
        let mut roots = tree::build(&selected);
        for r in &mut roots {
            r.sort_recursive();
        }
        let mut text = String::new();
        tree::render(&roots, &mut text);
        print!("{text}");
    } else {
        print_table(&samples, 15);
    }

    println!(
        "\nsnapshot: {} process(es) · collect {} ms · {} · {} logical CPU(s)",
        samples.len(),
        collect_ms,
        platform::os_version(),
        cpus
    );

    let report = build_report(
        opts,
        "snapshot",
        cpus,
        vec![SampleBlock {
            index: 0,
            elapsed_ms: 0,
            collect_ms,
            processes: samples,
        }],
    );
    write_outputs(opts, &report)
}

fn run_watch(opts: &Options) -> Result<(), String> {
    let _ = platform::install_stop_handler();
    let cpus = platform::logical_cpus();
    let filter = Filter::new(opts.pids.clone(), opts.names.clone());
    let interval = Duration::from_millis(opts.interval_ms as u64);
    let total = Duration::from_secs(opts.duration_sec as u64);

    let start = Instant::now();
    let mut prev_start: Option<Instant> = None;
    let mut prev: Vec<CollectedProcess> = Vec::new();
    let mut blocks: Vec<SampleBlock> = Vec::new();
    let mut csv: Option<CsvExport> = match &opts.csv {
        Some(path) => Some(CsvExport::create(path)?),
        None => None,
    };
    let mut collect_times: Vec<u64> = Vec::new();
    let mut index: u32 = 0;

    println!(
        "watch: interval {} ms · duration {} s · {} logical CPU(s) · Ctrl+C writes JSON",
        opts.interval_ms, opts.duration_sec, cpus
    );

    while start.elapsed() < total && !platform::stop_requested() {
        let sample_start = Instant::now();
        let wall_100ns = prev_start
            .map(|p| sample_start.duration_since(p).as_nanos() as u64 / 100)
            .unwrap_or(0);

        let mut curr = platform::collect_processes()?;
        let collect_ms = sample_start.elapsed().as_millis() as u64;
        collect_times.push(collect_ms);
        attach_windows(&mut curr, opts.with_windows);

        let samples = watch::build_watch_samples(&prev, &curr, wall_100ns, cpus);
        let samples: Vec<ProcessSample> = samples
            .into_iter()
            .filter(|s| filter.matches(&s.identity))
            .collect();

        let elapsed_ms = start.elapsed().as_millis() as u64;
        print_sample_line(index, elapsed_ms, collect_ms, &samples, opts.top);
        if let Some(writer) = csv.as_mut() {
            writer.append_sample(index, elapsed_ms, &samples)?;
        }
        blocks.push(SampleBlock {
            index,
            elapsed_ms,
            collect_ms,
            processes: samples,
        });

        prev = curr;
        prev_start = Some(sample_start);
        index += 1;

        let spent = sample_start.elapsed();
        if let Some(remaining) = interval.checked_sub(spent) {
            std::thread::sleep(remaining);
        }
    }

    let samples_taken = blocks.len();
    if samples_taken == 0 {
        println!("watch: no samples taken");
    } else {
        let total_collect: u64 = collect_times.iter().sum();
        let max_collect = collect_times.iter().copied().max().unwrap_or(0);
        println!(
            "\nwatch finished: {samples_taken} sample(s) · collect avg {:.1} ms · max {max_collect} ms",
            total_collect as f64 / samples_taken as f64
        );
        print_self_overhead(&blocks);
    }

    if let Some(path) = &opts.json {
        let report = build_report(opts, "watch", cpus, blocks);
        export::write_json(&report, path)?;
        println!("JSON: {path}");
    }
    if let Some(writer) = &csv {
        println!("CSV: {}", writer.path());
    }
    Ok(())
}

fn build_report(opts: &Options, mode: &str, cpus: u32, samples: Vec<SampleBlock>) -> Report {
    export::build_report(mode, make_meta(opts, cpus), samples)
}

fn write_outputs(opts: &Options, report: &Report) -> Result<(), String> {
    if let Some(path) = &opts.json {
        export::write_json(report, path)?;
        println!("JSON: {path}");
    }
    if let Some(path) = &opts.csv {
        let mut csv = CsvExport::create(path)?;
        for block in &report.samples {
            csv.append_sample(block.index, block.elapsed_ms, &block.processes)?;
        }
        println!("CSV: {path}");
    }
    Ok(())
}

fn print_table(samples: &[ProcessSample], limit: usize) {
    if samples.is_empty() {
        println!("(no processes matched)");
        return;
    }
    let mut ranked: Vec<&ProcessSample> = samples.iter().collect();
    ranked.sort_by(|a, b| {
        b.metrics
            .working_set_bytes
            .cmp(&a.metrics.working_set_bytes)
            .then_with(|| a.identity.pid.cmp(&b.identity.pid))
    });
    println!(
        "{:>7} {:<26} {:>12} {:>12} {:>8} {:>6} {:>6} {:>5} {:>9}",
        "PID", "NAME", "WS", "PRIV", "HANDLES", "GDI", "USER", "THR", "CPU(life)"
    );
    for s in ranked.iter().take(limit) {
        let m = &s.metrics;
        println!(
            "{:>7} {:<26} {:>12} {:>12} {:>8} {:>6} {:>6} {:>5} {:>9}",
            s.identity.pid,
            truncate(&s.identity.name, 26),
            m.working_set_bytes
                .map(human_bytes)
                .unwrap_or_else(|| "-".to_string()),
            m.private_bytes
                .map(human_bytes)
                .unwrap_or_else(|| "-".to_string()),
            m.handles
                .map(|v| v.to_string())
                .unwrap_or_else(|| "-".into()),
            m.gdi_objects
                .map(|v| v.to_string())
                .unwrap_or_else(|| "-".into()),
            m.user_objects
                .map(|v| v.to_string())
                .unwrap_or_else(|| "-".into()),
            m.threads,
            s.cpu_lifetime_pct
                .map(|v| format!("{v:.1}%"))
                .unwrap_or_else(|| "-".to_string())
        );
    }
    if ranked.len() > limit {
        println!(
            "… {} more (use --pid/--name or --tree to refine)",
            ranked.len() - limit
        );
    }
}

fn print_sample_line(
    index: u32,
    elapsed_ms: u64,
    collect_ms: u64,
    samples: &[ProcessSample],
    top: usize,
) {
    let total_cpu: f64 = samples
        .iter()
        .filter_map(|s| match (s.cpu_kernel_pct, s.cpu_user_pct) {
            (Some(k), Some(u)) => Some(k + u),
            _ => None,
        })
        .sum();
    // Rust's float `Sum` starts at -0.0; an empty sum (first sample) must
    // display as 0.0, and a CPU share can never be negative anyway.
    let total_cpu = total_cpu.max(0.0);
    println!(
        "[{index:>3}] {:>6}.{} s · {} procs · collect {} ms · cpu≈{:.1}%",
        elapsed_ms / 1000,
        (elapsed_ms % 1000) / 100,
        samples.len(),
        collect_ms,
        total_cpu
    );
    if top > 0 {
        let mut ranked: Vec<&ProcessSample> = samples
            .iter()
            .filter(|s| s.cpu_kernel_pct.is_some())
            .collect();
        ranked.sort_by(|a, b| {
            let at = a.cpu_kernel_pct.unwrap_or(0.0) + a.cpu_user_pct.unwrap_or(0.0);
            let bt = b.cpu_kernel_pct.unwrap_or(0.0) + b.cpu_user_pct.unwrap_or(0.0);
            bt.partial_cmp(&at)
                .unwrap_or(std::cmp::Ordering::Equal)
                .then_with(|| a.identity.pid.cmp(&b.identity.pid))
        });
        for s in ranked.iter().take(top) {
            let cpu = s.cpu_kernel_pct.unwrap_or(0.0) + s.cpu_user_pct.unwrap_or(0.0);
            if cpu < 0.01 {
                break;
            }
            println!(
                "          {cpu:>6.2}%  {} ({})",
                truncate(&s.identity.name, 32),
                s.identity.pid
            );
        }
    }
}

fn print_self_overhead(blocks: &[SampleBlock]) {
    let self_pid = process::id();
    let own: Vec<f64> = blocks
        .iter()
        .filter_map(|b| b.processes.iter().find(|s| s.identity.pid == self_pid))
        .filter_map(|s| match (s.cpu_kernel_pct, s.cpu_user_pct) {
            (Some(k), Some(u)) => Some(k + u),
            _ => None,
        })
        .collect();
    if !own.is_empty() {
        let avg = own.iter().sum::<f64>() / own.len() as f64;
        println!(
            "profiler self-cost: avg CPU {avg:.3}% of capacity over {} measured interval(s)",
            own.len()
        );
    }
}

fn truncate(s: &str, max: usize) -> String {
    if s.chars().count() <= max {
        return s.to_string();
    }
    let cut: String = s.chars().take(max.saturating_sub(1)).collect();
    format!("{cut}…")
}

fn human_bytes(bytes: u64) -> String {
    const UNITS: [&str; 5] = ["B", "KiB", "MiB", "GiB", "TiB"];
    let mut v = bytes as f64;
    let mut unit = 0;
    while v >= 1024.0 && unit < UNITS.len() - 1 {
        v /= 1024.0;
        unit += 1;
    }
    if unit == 0 {
        format!("{bytes} B")
    } else {
        format!("{v:.1} {}", UNITS[unit])
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parse_minimal_watch() {
        let args: Vec<String> = ["watch", "--interval-ms", "500", "--duration-sec", "30"]
            .iter()
            .map(|s| s.to_string())
            .collect();
        let opts = parse_args(&args).expect("parses");
        assert_eq!(opts.mode, Mode::Watch);
        assert_eq!(opts.interval_ms, 500);
        assert_eq!(opts.duration_sec, 30);
        assert_eq!(opts.with_windows, true);
    }

    #[test]
    fn rejects_tiny_interval() {
        let args: Vec<String> = ["watch", "--interval-ms", "10"]
            .iter()
            .map(|s| s.to_string())
            .collect();
        assert!(parse_args(&args).is_err());
    }

    #[test]
    fn unknown_flag_is_an_error() {
        let args: Vec<String> = vec!["snapshot".to_string(), "--bogus".to_string()];
        assert!(parse_args(&args).is_err());
    }

    #[test]
    fn human_bytes_formats() {
        assert_eq!(human_bytes(512), "512 B");
        assert_eq!(human_bytes(2048), "2.0 KiB");
        assert_eq!(human_bytes(5 * 1024 * 1024), "5.0 MiB");
    }

    #[test]
    fn truncate_respects_char_boundaries() {
        assert_eq!(truncate("abc", 10), "abc");
        assert_eq!(truncate("abcdefgh", 4), "abc…");
    }
}
