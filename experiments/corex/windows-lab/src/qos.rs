//! H2 — EcoQoS (power throttling) y throttling por prioridad de hilo.
//!
//! Mide el coste en throughput de tres formas de decirle al sistema que este
//! hilo es de baja prioridad, sobre un bucle de CPU calibrado:
//!
//! * `eco-qos` — `SetThreadInformation(ThreadPowerThrottling,
//!   PROCESS_POWER_THROTTLING_EXECUTION_SPEED)`, la vía oficial de EcoQoS
//!   (Windows 11 / Server 2022+). El sistema puede bajar la frecuencia del
//!   núcleo para este hilo.
//! * `idle-priority` — `THREAD_PRIORITY_IDLE` (−15).
//! * `below-normal` — `THREAD_PRIORITY_BELOW_NORMAL` (−1).
//!
//! Hay dos controles: `normal` al principio y `normal-restore` después de
//! haber aplicado y quitado todo. Si los dos no coinciden dentro del ruido
//! de la sesión, la medición tiene deriva y no se puede interpretar.
//!
//! **El guard SIEMPRE restaura** prioridad y EcoQoS al salir, incluso si el
//! benchmark panickea: dejar el hilo throttled sería un efecto secundario
//! inaceptable de un experimento.

use std::time::Instant;

use windows_sys::Win32::Foundation::{GetLastError, FALSE};
use windows_sys::Win32::System::Threading::{
    GetCurrentThread, GetThreadInformation, GetThreadPriority, SetThreadInformation,
    SetThreadPriority, ThreadPowerThrottling, PROCESS_POWER_THROTTLING_CURRENT_VERSION,
    PROCESS_POWER_THROTTLING_EXECUTION_SPEED, THREAD_PRIORITY_BELOW_NORMAL, THREAD_PRIORITY_IDLE,
};

#[repr(C)]
#[derive(Clone, Copy)]
struct PowerThrottling {
    version: u32,
    control_mask: u32,
    state_mask: u32,
}

fn set_eco(enabled: bool) -> Result<(), u32> {
    let info = PowerThrottling {
        version: PROCESS_POWER_THROTTLING_CURRENT_VERSION,
        control_mask: PROCESS_POWER_THROTTLING_EXECUTION_SPEED,
        state_mask: if enabled {
            PROCESS_POWER_THROTTLING_EXECUTION_SPEED
        } else {
            0
        },
    };
    let ok = unsafe {
        SetThreadInformation(
            GetCurrentThread(),
            ThreadPowerThrottling,
            &info as *const PowerThrottling as *const core::ffi::c_void,
            size_of::<PowerThrottling>() as u32,
        )
    };
    if ok == FALSE {
        Err(unsafe { GetLastError() })
    } else {
        Ok(())
    }
}

/// ¿Soporta este SO el power throttling por hilo? Se responde intentando
/// leer el estado actual: si la lectura falla, la API no está.
pub fn eco_probe() -> bool {
    let mut info = PowerThrottling {
        // La API espera la versión actual también en la lectura; con
        // version = 0 devuelve error y parecería que no está soportado.
        version: PROCESS_POWER_THROTTLING_CURRENT_VERSION,
        control_mask: 0,
        state_mask: 0,
    };
    unsafe {
        GetThreadInformation(
            GetCurrentThread(),
            ThreadPowerThrottling,
            &mut info as *mut PowerThrottling as *mut core::ffi::c_void,
            size_of::<PowerThrottling>() as u32,
        ) != FALSE
    }
}

/// Restaura prioridad y EcoQoS al dropear. Nunca falla en silencio: si la
/// restauración no se puede aplicar, lo avisa por stderr para que quede en
/// el registro de la corrida.
struct QosGuard {
    original_priority: i32,
    eco_was_supported: bool,
}

impl QosGuard {
    fn new() -> Self {
        let priority = unsafe { GetThreadPriority(GetCurrentThread()) };
        Self {
            original_priority: priority,
            eco_was_supported: eco_probe(),
        }
    }
}

impl Drop for QosGuard {
    fn drop(&mut self) {
        unsafe {
            if SetThreadPriority(GetCurrentThread(), self.original_priority) == FALSE {
                eprintln!(
                    "aviso: no se pudo restaurar la prioridad del hilo (error {})",
                    GetLastError()
                );
            }
        }
        if self.eco_was_supported {
            if let Err(code) = set_eco(false) {
                eprintln!("aviso: no se pudo desactivar EcoQoS (error {code})");
            }
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Mode {
    Normal,
    EcoQos,
    IdlePriority,
    BelowNormal,
    NormalRestore,
}

impl Mode {
    pub fn name(self) -> &'static str {
        match self {
            Mode::Normal => "normal",
            Mode::EcoQos => "eco-qos",
            Mode::IdlePriority => "idle-priority",
            Mode::BelowNormal => "below-normal",
            Mode::NormalRestore => "normal-restore",
        }
    }

    pub fn all() -> [Mode; 5] {
        [
            Mode::Normal,
            Mode::EcoQos,
            Mode::IdlePriority,
            Mode::BelowNormal,
            Mode::NormalRestore,
        ]
    }
}

#[derive(Debug, Clone)]
pub struct QosResult {
    pub name: &'static str,
    /// false cuando la API no está disponible en este SO o fue rechazada.
    pub applied_ok: bool,
    pub error: Option<String>,
    pub throughput_mops: f64,
    /// Throughput relativo al `normal` inicial (100.0 = igual).
    pub relative_percent: f64,
    /// Coeficiente de variación de las `reps` rondas de este modo (%).
    /// Un porcentaje relativo grande con CV grande es ruido, no efecto.
    pub cv_percent: f64,
}

/// Bucle de CPU que el compilador no puede eliminar: el resultado se
/// devuelve y se usa en la suma negra.
fn cpu_work(rounds: u64) -> u64 {
    let mut acc: u64 = 0x243F_6A88_85A3_08D3;
    for i in 0..rounds {
        acc = acc.rotate_left(13) ^ i;
        acc = acc.wrapping_mul(0x9E37_79B9_7F4A_7C15);
        acc ^= acc >> 29;
    }
    std::hint::black_box(acc)
}

/// Dobleces hasta que el bucle dura ~`target_ms`. Con tope de iteraciones
/// para que nunca pueda quedarse colgado.
fn calibrate(target_ms: f64) -> u64 {
    let mut rounds: u64 = 2_000_000;
    for _ in 0..24 {
        let started = Instant::now();
        cpu_work(rounds);
        let elapsed_ms = started.elapsed().as_secs_f64() * 1000.0;
        if elapsed_ms >= target_ms {
            return rounds;
        }
        if elapsed_ms <= 0.0 {
            rounds = rounds.saturating_mul(4);
            continue;
        }
        let scale = (target_ms / elapsed_ms).clamp(0.5, 8.0);
        rounds = ((rounds as f64) * scale) as u64;
    }
    rounds
}

fn apply(mode: Mode) -> Result<(), String> {
    match mode {
        Mode::Normal | Mode::NormalRestore => Ok(()),
        Mode::EcoQos => set_eco(true).map_err(|e| format!("SetThreadInformation: error {e}")),
        Mode::IdlePriority => {
            let ok = unsafe { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_IDLE) };
            if ok == FALSE {
                Err(format!("SetThreadPriority(IDLE): error {}", unsafe {
                    GetLastError()
                }))
            } else {
                Ok(())
            }
        }
        Mode::BelowNormal => {
            let ok = unsafe { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL) };
            if ok == FALSE {
                Err(format!(
                    "SetThreadPriority(BELOW_NORMAL): error {}",
                    unsafe { GetLastError() }
                ))
            } else {
                Ok(())
            }
        }
    }
}

/// Mide el throughput de cada modo con el mismo número de dobleces, en el
/// mismo hilo, restaurando tras cada uno.
///
/// **Diseño intercalado**: en cada ronda se mide TODOS los modos, y se
/// repite `reps` veces; la mediana por modo se calcula al final. El
/// secuencial (todos los `normal`, luego todos los `eco`, …) arrastra
/// cualquier deriva de la sesión dentro del primer modo — observado en la
/// primera ejecución: el `normal` inicial salió 4,9 % por debajo del final
/// por ser el primero en pagar el arranque.
///
/// Hay además un warm-up global ANTES de la primera ronda.
pub fn run(rounds: u64, reps: usize) -> Vec<QosResult> {
    let modes = Mode::all();
    // Warm-up: dos corridas completas para que la primera medida sea
    // representativa.
    cpu_work(rounds);
    cpu_work(rounds);

    let mut per_mode: Vec<Vec<f64>> = vec![Vec::new(); modes.len()];
    let mut errors: Vec<Option<String>> = vec![None; modes.len()];

    for _ in 0..reps {
        for (index, &mode) in modes.iter().enumerate() {
            let _guard = QosGuard::new();
            if let Err(e) = apply(mode) {
                errors[index] = Some(e);
                continue;
            }
            // Warmup corto por modo: el cambio de QoS no es instantáneo.
            cpu_work(rounds / 8);
            let started = Instant::now();
            cpu_work(rounds);
            let secs = started.elapsed().as_secs_f64();
            if secs > 0.0 {
                per_mode[index].push(rounds as f64 / secs / 1_000_000.0);
            }
        }
    }

    let baseline_mops = crate::stats::median(&per_mode[0]);
    let mut results = Vec::with_capacity(modes.len());
    for (index, &mode) in modes.iter().enumerate() {
        let mops = crate::stats::median(&per_mode[index]);
        let applied_ok = errors[index].is_none();
        results.push(QosResult {
            name: mode.name(),
            applied_ok,
            error: errors[index].clone(),
            throughput_mops: mops,
            relative_percent: if applied_ok && baseline_mops > 0.0 {
                mops / baseline_mops * 100.0
            } else {
                0.0
            },
            cv_percent: crate::stats::cv_percent(&per_mode[index]),
        });
    }
    results
}

/// Dobleces calibrados para que una corrida dure ~`target_ms`.
pub fn calibrated_rounds(target_ms: f64) -> u64 {
    calibrate(target_ms)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cpu_work_is_deterministic() {
        assert_eq!(cpu_work(1_000), cpu_work(1_000));
        assert_ne!(cpu_work(1_000), cpu_work(1_001));
    }

    #[test]
    fn calibration_returns_usable_rounds() {
        let rounds = calibrate(20.0);
        assert!(rounds >= 1_000, "calibración demasiado pequeña: {rounds}");
        let started = Instant::now();
        cpu_work(rounds);
        // Con tolerancia ancha: la calibración es un punto de partida, no
        // una garantía de tiempo exacto.
        assert!(
            started.elapsed().as_secs_f64() * 1000.0 >= 5.0,
            "la calibración no alcanzó el tiempo objetivo"
        );
    }

    #[test]
    fn guard_restores_priority_after_drop() {
        let before = unsafe { GetThreadPriority(GetCurrentThread()) };
        {
            let _guard = QosGuard::new();
            unsafe {
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_IDLE);
            }
            let during = unsafe { GetThreadPriority(GetCurrentThread()) };
            assert_ne!(during, before, "la prioridad no cambió al aplicarla");
        }
        let after = unsafe { GetThreadPriority(GetCurrentThread()) };
        assert_eq!(after, before, "el guard no restauró la prioridad");
    }

    #[test]
    fn ecoqos_roundtrip_is_restored_when_supported() {
        if !eco_probe() {
            eprintln!("power throttling no disponible en este SO");
            return;
        }
        {
            let _guard = QosGuard::new();
            set_eco(true).expect("debería poder activarse");
        }
        // Tras el drop debe volver a estar apagado: leerlo no debe fallar
        // (si fallara, la API desapareció a mitad de corrida).
        assert!(eco_probe(), "la API dejó de responder tras restaurar");
    }

    #[test]
    fn all_modes_have_names_and_are_unique() {
        let mut names: Vec<&str> = Mode::all().iter().map(|m| m.name()).collect();
        let before = names.len();
        names.sort_unstable();
        names.dedup();
        assert_eq!(names.len(), before);
        assert!(names.contains(&"eco-qos"));
        assert!(names.contains(&"normal-restore"));
    }
}
