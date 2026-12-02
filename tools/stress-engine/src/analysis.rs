//! Análisis puro de la corrida: pendiente de memoria, degradación de
//! throughput y veredicto. Todo aquí es matemática sin Win32 para poder
//! testear los umbrales con datos sintéticos — un veredicto que no se
//! puede testear no es un veredicto.

use serde::Serialize;

use crate::health::Sample;

/// Pendiente mínimos cuadrados en unidades/segundo. Con <2 puntos o xs
/// iguales, 0.0 (sin información, no "sin crecimiento": el llamador
/// decide con el número de muestras).
pub fn slope_per_sec(t_ms: &[u128], values: &[f64]) -> f64 {
    if t_ms.len() != values.len() || t_ms.len() < 2 {
        return 0.0;
    }
    let n = t_ms.len() as f64;
    let xs: Vec<f64> = t_ms.iter().map(|&t| t as f64 / 1000.0).collect();
    let mean_x = xs.iter().sum::<f64>() / n;
    let mean_y = values.iter().sum::<f64>() / n;
    let mut num = 0.0;
    let mut den = 0.0;
    for (x, y) in xs.iter().zip(values) {
        num += (x - mean_x) * (y - mean_y);
        den += (x - mean_x) * (x - mean_x);
    }
    if den == 0.0 {
        0.0
    } else {
        num / den
    }
}

/// Degradación de throughput: compara la última ventana con la mediana de
/// la primera mitad (media de los dos centrales si hay número par).
/// Devuelve el % de caída (positivo = peor al final). Sin ventanas
/// suficientes devuelve 0.0.
pub fn degradation_percent(window_ops_per_s: &[f64]) -> f64 {
    if window_ops_per_s.len() < 4 {
        return 0.0;
    }
    let half = window_ops_per_s.len() / 2;
    let mut first_half = window_ops_per_s[..half].to_vec();
    first_half.sort_by(|a, b| a.partial_cmp(b).expect("NaN en ventanas"));
    let n = first_half.len();
    let baseline = if n % 2 == 1 {
        first_half[n / 2]
    } else {
        (first_half[n / 2 - 1] + first_half[n / 2]) / 2.0
    };
    let last = *window_ops_per_s.last().expect("len >= 4");
    if baseline <= 0.0 {
        return 0.0;
    }
    (1.0 - last / baseline) * 100.0
}

/// Ventanas de throughput a partir de muestras acumuladas: diferencia de
/// `ops` entre muestras consecutivas sobre el delta de tiempo.
pub fn window_throughputs(samples: &[Sample]) -> Vec<f64> {
    samples
        .windows(2)
        .filter_map(|pair| {
            let (a, b) = (&pair[0], &pair[1]);
            let dt_s = (b.t_ms.saturating_sub(a.t_ms)) as f64 / 1000.0;
            if dt_s <= 0.0 {
                return None;
            }
            Some((b.ops.saturating_sub(a.ops)) as f64 / dt_s)
        })
        .collect()
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "snake_case")]
pub enum VerdictLevel {
    Pass,
    /// Señal que un humano debe revisar antes de afirmar "estable".
    Suspect,
    /// Colapso claro (degradación fuerte o handles perdidos sin control).
    Fail,
}

#[derive(Debug, Clone, Serialize)]
pub struct Verdict {
    pub level: VerdictLevel,
    pub reasons: Vec<String>,
}

/// Umbrales documentados (medidos en el informe, no arbitrarios):
/// * `fail`: degradación > 50 %, o handles crecidos > 2000.
/// * `suspect`: degradación > 20 %, o memoria crecida > 16 MiB con
///   pendiente > 512 KiB/s (solo si el escenario no espera crecimiento),
///   o handles crecidos > 500.
pub fn verdict(
    degradation_percent: f64,
    ws_growth_bytes: i64,
    ws_slope_bytes_per_s: f64,
    handle_growth: i64,
    heap_growth_expected: bool,
) -> Verdict {
    let mut reasons = Vec::new();
    let mut level = VerdictLevel::Pass;

    if degradation_percent > 50.0 {
        level = VerdictLevel::Fail;
        reasons.push(format!(
            "throughput cayó {degradation_percent:.1}% respecto a la primera mitad"
        ));
    } else if degradation_percent > 20.0 {
        level = VerdictLevel::Suspect;
        reasons.push(format!(
            "throughput cayó {degradation_percent:.1}% (>20%) — revisar"
        ));
    }

    if handle_growth > 2000 && level == VerdictLevel::Pass {
        level = VerdictLevel::Fail;
        reasons.push(format!(
            "handles +{handle_growth} (posible fuga de handles)"
        ));
    } else if handle_growth > 500 && level == VerdictLevel::Pass {
        level = VerdictLevel::Suspect;
        reasons.push(format!("handles +{handle_growth}"));
    }

    if !heap_growth_expected
        && ws_growth_bytes > 16 * 1024 * 1024
        && ws_slope_bytes_per_s > 512.0 * 1024.0
        && level == VerdictLevel::Pass
    {
        level = VerdictLevel::Suspect;
        reasons.push(format!(
            "working set +{:.1} MiB con pendiente {:.1} KiB/s",
            ws_growth_bytes as f64 / (1024.0 * 1024.0),
            ws_slope_bytes_per_s / 1024.0
        ));
    }

    if reasons.is_empty() {
        reasons.push("sin señales de degradación o fugas".to_string());
    }
    Verdict { level, reasons }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::health::Sample;

    fn sample(t_ms: u128, ops: u64) -> Sample {
        Sample {
            t_ms,
            working_set_bytes: 0,
            private_bytes: 0,
            handles: 10,
            ops,
        }
    }

    #[test]
    fn slope_recovers_a_known_line() {
        // 1000 ops/s exactos: 0..5000 ops en 0..5000 ms.
        let t: Vec<u128> = (0..=5).map(|i| i * 1000).collect();
        let v: Vec<f64> = (0..=5).map(|i| (i * 1000) as f64).collect();
        let s = slope_per_sec(&t, &v);
        assert!((s - 1000.0).abs() < 1e-6, "{s}");
    }

    #[test]
    fn slope_is_zero_without_information() {
        assert_eq!(slope_per_sec(&[], &[]), 0.0);
        assert_eq!(slope_per_sec(&[0], &[5.0]), 0.0);
        assert_eq!(slope_per_sec(&[0, 0], &[1.0, 2.0]), 0.0);
    }

    #[test]
    fn degradation_uses_median_of_first_half_vs_last() {
        // primera mitad [100,100] → mediana 100; última ventana 50 → 50%.
        let windows = vec![100.0, 100.0, 110.0, 95.0, 50.0];
        assert!((degradation_percent(&windows) - 50.0).abs() < 1e-9);
        // mitad par [90,100] → mediana (90+100)/2 = 95; última 47.5 → 50%.
        let windows = vec![90.0, 100.0, 70.0, 80.0, 47.5];
        assert!((degradation_percent(&windows) - 50.0).abs() < 1e-9);
    }

    #[test]
    fn degradation_is_zero_with_too_few_windows() {
        assert_eq!(degradation_percent(&[100.0, 50.0]), 0.0);
    }

    #[test]
    fn window_throughputs_computes_deltas() {
        let samples = vec![sample(0, 0), sample(1000, 500), sample(2000, 1500)];
        let windows = window_throughputs(&samples);
        assert_eq!(windows.len(), 2);
        assert!((windows[0] - 500.0).abs() < 1e-6);
        assert!((windows[1] - 1000.0).abs() < 1e-6);
    }

    #[test]
    fn verdict_pass_on_quiet_run() {
        let v = verdict(0.0, 1024, 10.0, 3, false);
        assert_eq!(v.level, VerdictLevel::Pass);
        assert_eq!(v.reasons.len(), 1);
    }

    #[test]
    fn verdict_fails_on_collapse_and_handle_leak() {
        let v = verdict(60.0, 0, 0.0, 0, false);
        assert_eq!(v.level, VerdictLevel::Fail);
        let v = verdict(0.0, 0, 0.0, 3000, false);
        assert_eq!(v.level, VerdictLevel::Fail);
        assert!(v.reasons[0].contains("handles"));
    }

    #[test]
    fn verdict_suspects_memory_growth_unless_expected() {
        let growth = 32 * 1024 * 1024;
        let slope = 1024.0 * 1024.0;
        let v = verdict(0.0, growth, slope, 0, false);
        assert_eq!(v.level, VerdictLevel::Suspect);
        // El mismo patrón en alloc-churn es esperado: no flaggear.
        let v = verdict(0.0, growth, slope, 0, true);
        assert_eq!(v.level, VerdictLevel::Pass);
    }

    #[test]
    fn verdict_suspects_moderate_degradation_band() {
        let v = verdict(30.0, 0, 0.0, 0, false);
        assert_eq!(v.level, VerdictLevel::Suspect, "20–50% es Suspect");
        let v = verdict(55.0, 0, 0.0, 0, false);
        assert_eq!(v.level, VerdictLevel::Fail, ">50% es Fail");
    }
}
