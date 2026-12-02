//! H1 — Precisión de `Sleep` frente a waitable timers.
//!
//! Mide la latencia real de despertar para pedidos de 1, 2, 5, 10 y 15 ms
//! con tres métodos:
//!
//! * `sleep` — `Sleep(ms)` tal cual, sin tocar la resolución del reloj.
//! * `timer-hires` — `CreateWaitableTimerExW` con
//!   `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` (Windows 10 1803+).
//! * `timer-std` — el mismo timer sin el flag, para aislar el efecto.
//!
//! No se llama a `timeBeginPeriod`: el objetivo es medir el comportamiento
//! por defecto que vería un proceso que no toca la resolución del sistema.

use std::time::Instant;

use windows_sys::Win32::Foundation::{CloseHandle, FALSE, HANDLE, WAIT_OBJECT_0};
use windows_sys::Win32::System::Threading::{
    CreateWaitableTimerExW, SetWaitableTimer, Sleep, WaitForSingleObject,
    CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, INFINITE, TIMER_ALL_ACCESS,
};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Method {
    Sleep,
    TimerHiRes,
    TimerStd,
}

impl Method {
    pub fn name(self) -> &'static str {
        match self {
            Method::Sleep => "sleep",
            Method::TimerHiRes => "timer-hires",
            Method::TimerStd => "timer-std",
        }
    }

    pub fn all() -> [Method; 3] {
        [Method::Sleep, Method::TimerHiRes, Method::TimerStd]
    }
}

#[derive(Debug, Clone)]
pub struct TimerResult {
    pub method: &'static str,
    pub requested_ms: u64,
    pub samples_ms: Vec<f64>,
    pub median_ms: f64,
    pub p95_ms: f64,
    pub jitter_ms: f64,
    /// Coeficiente de variación de la serie (%): indica si la mediana es
    /// estable o si el sistema estaba inquieto durante la corrida.
    pub cv_percent: f64,
    /// media − pedido: el sesgo sistemático (cuánto se pasa de largo).
    pub error_ms: f64,
    /// % de muestras que tardaron más de pedido + 1 ms.
    pub overslept_percent: f64,
}

impl TimerResult {
    fn from_samples(method: Method, requested_ms: u64, samples_ms: Vec<f64>) -> Self {
        let median_ms = crate::stats::median(&samples_ms);
        let p95_ms = crate::stats::percentile(&samples_ms, 0.95);
        let jitter_ms = crate::stats::stddev(&samples_ms);
        let cv_percent = crate::stats::cv_percent(&samples_ms);
        let error_ms = crate::stats::mean(&samples_ms) - requested_ms as f64;
        let overslept = samples_ms
            .iter()
            .filter(|&&v| v > requested_ms as f64 + 1.0)
            .count();
        let overslept_percent = if samples_ms.is_empty() {
            0.0
        } else {
            overslept as f64 / samples_ms.len() as f64 * 100.0
        };
        Self {
            method: method.name(),
            requested_ms,
            samples_ms,
            median_ms,
            p95_ms,
            jitter_ms,
            cv_percent,
            error_ms,
            overslept_percent,
        }
    }
}

/// Crea un waitable timer con el flag indicado. Devuelve `None` si Windows
/// no lo permite (p. ej. el flag de alta resolución en un SO antiguo).
fn create_timer(high_resolution: bool) -> Option<HANDLE> {
    let flags = if high_resolution {
        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
    } else {
        0
    };
    let handle = unsafe {
        CreateWaitableTimerExW(std::ptr::null(), std::ptr::null(), flags, TIMER_ALL_ACCESS)
    };
    if handle.is_null() {
        None
    } else {
        Some(handle)
    }
}

/// Toma `reps` muestras de latencia real para un (método, intervalo).
pub fn measure(method: Method, requested_ms: u64, reps: usize) -> Vec<f64> {
    let mut samples = Vec::with_capacity(reps);
    let timer = match method {
        Method::Sleep => None,
        Method::TimerHiRes => create_timer(true),
        Method::TimerStd => create_timer(false),
    };
    // Si el timer no se pudo crear, la serie queda vacía y el llamador la
    // reporta como no disponible (en vez de devolver ceros inventados).
    if method != Method::Sleep && timer.is_none() {
        return samples;
    }

    for _ in 0..reps {
        let started = Instant::now();
        match method {
            Method::Sleep => unsafe {
                Sleep(requested_ms.min(u32::MAX as u64) as u32);
            },
            _ => {
                let handle = timer.expect("timer ya verificado");
                // Due time negativo = relativo, en unidades de 100 ns.
                let due: i64 = -(requested_ms as i64 * 10_000);
                let armed =
                    unsafe { SetWaitableTimer(handle, &due, 0, None, std::ptr::null(), FALSE) };
                if armed == 0 {
                    continue;
                }
                unsafe {
                    let waited = WaitForSingleObject(handle, INFINITE);
                    if waited != WAIT_OBJECT_0 {
                        // Señal inesperada (o timeout): la muestra no sirve.
                        continue;
                    }
                }
            }
        }
        samples.push(started.elapsed().as_secs_f64() * 1000.0);
    }

    if let Some(handle) = timer {
        unsafe {
            CloseHandle(handle);
        }
    }
    samples
}

/// Corre la matriz completa y devuelve un resultado por (método, intervalo).
pub fn run(reps: usize, intervals_ms: &[u64]) -> Vec<TimerResult> {
    let mut results = Vec::new();
    for &interval in intervals_ms {
        for method in Method::all() {
            let samples = measure(method, interval, reps);
            results.push(TimerResult::from_samples(method, interval, samples));
        }
    }
    results
}

/// Comprobación mínima de que el timer de alta resolución existe en este SO.
pub fn high_resolution_timer_available() -> bool {
    match create_timer(true) {
        Some(handle) => {
            unsafe {
                CloseHandle(handle);
            }
            true
        }
        None => false,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn sleep_produces_non_empty_samples() {
        let samples = measure(Method::Sleep, 1, 3);
        assert_eq!(samples.len(), 3, "Sleep no devolvió muestras");
        assert!(samples.iter().all(|&v| v >= 0.0));
    }

    #[test]
    fn sleep_never_returns_faster_than_requested() {
        // Un Sleep(5) no puede despertar antes de 5 ms en Windows; si lo
        // hace, la medición no sirve.
        for sample in measure(Method::Sleep, 5, 5) {
            assert!(sample >= 4.5, "despertó antes de tiempo: {sample} ms");
        }
    }

    #[test]
    fn waitable_timer_wakes_when_available() {
        let samples = measure(Method::TimerHiRes, 2, 3);
        if samples.is_empty() {
            // SO sin CREATE_WAITABLE_TIMER_HIGH_RESOLUTION: se acepta, pero
            // queda registrado como no disponible, no como ceros.
            eprintln!("high-resolution timer no disponible en este SO");
            return;
        }
        assert_eq!(samples.len(), 3);
        assert!(samples.iter().all(|&v| v >= 1.5), "{samples:?}");
    }

    #[test]
    fn standard_timer_wakes_when_available() {
        let samples = measure(Method::TimerStd, 2, 3);
        if samples.is_empty() {
            eprintln!("waitable timer no disponible en este SO");
            return;
        }
        assert_eq!(samples.len(), 3);
    }

    #[test]
    fn result_computes_stats_from_samples() {
        let r = TimerResult::from_samples(Method::Sleep, 10, vec![10.0, 11.0, 12.0, 40.0]);
        assert_eq!(r.method, "sleep");
        assert_eq!(r.requested_ms, 10);
        assert!((r.median_ms - 11.5).abs() < 1e-9);
        assert!(r.p95_ms >= r.median_ms);
        assert!(r.error_ms > 0.0);
        assert!(
            (r.overslept_percent - 50.0).abs() < 1e-9,
            "{}",
            r.overslept_percent
        );
    }

    #[test]
    fn empty_series_reports_zero_stats_not_phantom_values() {
        let r = TimerResult::from_samples(Method::TimerHiRes, 1, vec![]);
        assert_eq!(r.median_ms, 0.0);
        assert_eq!(r.overslept_percent, 0.0);
    }

    #[test]
    fn high_resolution_flag_is_reported() {
        // No falla si el SO no lo soporta: solo debe ser coherente.
        let available = high_resolution_timer_available();
        if available {
            assert!(!measure(Method::TimerHiRes, 1, 1).is_empty());
        }
    }
}
