//! Muestreo de salud del proceso (Win32) durante la carga.
//!
//! Tres series: working set, bytes privados y handles. Son las tres
//! señales disponibles sin privilegios: memoria residente, memoria
//! comprometida y fugas de handles (el leak de recursos que el heap no
//! muestra).

use std::time::Instant;

use windows_sys::Win32::System::ProcessStatus::{GetProcessMemoryInfo, PROCESS_MEMORY_COUNTERS_EX};
use windows_sys::Win32::System::Threading::{GetCurrentProcess, GetProcessHandleCount};

#[derive(Debug, Clone)]
pub struct Sample {
    /// ms desde el inicio de la corrida.
    pub t_ms: u128,
    pub working_set_bytes: u64,
    pub private_bytes: u64,
    pub handles: u32,
    /// Acumulado de operaciones en el momento de la muestra.
    pub ops: u64,
}

/// Toma una muestra del proceso actual. `ops` es el acumulado de
/// operaciones en el momento de la consulta. Devuelve `None` si Win32
/// rechaza la consulta (no debe pasar sin privilegios especiales; si
/// pasa, el experimento se reporta con muestras insuficientes, no con
/// ceros).
pub fn take_sample(started: &Instant, ops: u64) -> Option<Sample> {
    let mut counters = PROCESS_MEMORY_COUNTERS_EX {
        cb: std::mem::size_of::<PROCESS_MEMORY_COUNTERS_EX>() as u32,
        PageFaultCount: 0,
        PeakWorkingSetSize: 0,
        WorkingSetSize: 0,
        QuotaPeakPagedPoolUsage: 0,
        QuotaPagedPoolUsage: 0,
        QuotaPeakNonPagedPoolUsage: 0,
        QuotaNonPagedPoolUsage: 0,
        PagefileUsage: 0,
        PeakPagefileUsage: 0,
        PrivateUsage: 0,
    };
    let ok = unsafe {
        GetProcessMemoryInfo(
            GetCurrentProcess(),
            &mut counters as *mut PROCESS_MEMORY_COUNTERS_EX
                as *mut windows_sys::Win32::System::ProcessStatus::PROCESS_MEMORY_COUNTERS,
            std::mem::size_of::<PROCESS_MEMORY_COUNTERS_EX>() as u32,
        )
    };
    if ok == 0 {
        return None;
    }
    let mut handles: u32 = 0;
    if unsafe { GetProcessHandleCount(GetCurrentProcess(), &mut handles) } == 0 {
        return None;
    }
    Some(Sample {
        t_ms: started.elapsed().as_millis(),
        working_set_bytes: counters.WorkingSetSize as u64,
        private_bytes: counters.PrivateUsage as u64,
        handles,
        ops,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn sample_is_readable_in_this_process() {
        let started = Instant::now();
        let sample = take_sample(&started, 42).expect("Win32 rechazó la consulta de memoria");
        assert!(sample.working_set_bytes > 0, "working set vacío");
        assert!(sample.private_bytes > 0, "bytes privados vacíos");
        assert!(sample.handles > 0, "0 handles es inverosímil");
        assert_eq!(sample.ops, 42);
    }

    #[test]
    fn sample_values_are_monotonic_in_time_and_carry_ops() {
        let started = Instant::now();
        let first = take_sample(&started, 0).unwrap();
        std::thread::sleep(std::time::Duration::from_millis(5));
        let second = take_sample(&started, 7).unwrap();
        assert!(second.t_ms >= first.t_ms);
        assert_eq!(second.ops, 7);
    }
}
