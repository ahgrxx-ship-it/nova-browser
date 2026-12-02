//! CORE-X · Stability Lab — detección de fugas con un allocator
//! contador y verificación de UB/carreras con Miri.
//!
//! Dos mecanismos apuntan a la misma propiedad (ciclos de trabajo reales
//! no retienen memoria), en dos entornos distintos:
//!
//! * **Nativo**: `#[global_allocator]` cuenta allocs/bytes en vivo. Tras
//!   calentar, `live_bytes` debe volver exactamente al baseline después de
//!   N ciclos. Es preciso (vea el heap, no el working set del SO).
//! * **Miri**: sin allocator propio (Miri no lo soporta de forma
//!   fiable); en su lugar se ejecutan los mismos ciclos y el detector de
//!   fugas integrado de Miri revisa el proceso al salir. Además hay
//!   tests demo (solo existen bajo Miri, `#[ignore]`) que **demuestran
//!   que el detector funciona**: si Miri no detectara la carrera/UB
//!   intencionados, esos tests pasarían en silencio y la corrida limpia
//!   no significaría nada.
//!
//! Los tests que miden toman `MEASURE_LOCK`: los contadores son globales
//! y `cargo test` corre en paralelo (lección del Memory Lab).

use std::alloc::{GlobalAlloc, Layout, System};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Mutex;

/// Contadores globales del allocator.
#[derive(Default)]
pub struct Counters {
    pub allocs: AtomicU64,
    pub deallocs: AtomicU64,
    pub bytes_alloc: AtomicU64,
    pub bytes_dealloc: AtomicU64,
    pub live_bytes: AtomicU64,
    pub peak_live_bytes: AtomicU64,
}

pub static COUNTERS: Counters = Counters {
    allocs: AtomicU64::new(0),
    deallocs: AtomicU64::new(0),
    bytes_alloc: AtomicU64::new(0),
    bytes_dealloc: AtomicU64::new(0),
    live_bytes: AtomicU64::new(0),
    peak_live_bytes: AtomicU64::new(0),
};

thread_local! {
    // Constant TLS initialization cannot allocate or recurse into the allocator.
    static THREAD_COUNTERS: Counters = const { Counters {
        allocs: AtomicU64::new(0), deallocs: AtomicU64::new(0),
        bytes_alloc: AtomicU64::new(0), bytes_dealloc: AtomicU64::new(0),
        live_bytes: AtomicU64::new(0), peak_live_bytes: AtomicU64::new(0),
    } };
}

pub struct CountingAllocator;

fn record_alloc(size: u64) {
    let _ = THREAD_COUNTERS.try_with(|c| {
        c.allocs.fetch_add(1, Ordering::Relaxed);
        c.bytes_alloc.fetch_add(size, Ordering::Relaxed);
        let live = c
            .live_bytes
            .fetch_add(size, Ordering::Relaxed)
            .wrapping_add(size);
        c.peak_live_bytes.fetch_max(live, Ordering::Relaxed);
    });
    COUNTERS.allocs.fetch_add(1, Ordering::Relaxed);
    COUNTERS.bytes_alloc.fetch_add(size, Ordering::Relaxed);
    let live = COUNTERS.live_bytes.fetch_add(size, Ordering::Relaxed) + size;
    COUNTERS.peak_live_bytes.fetch_max(live, Ordering::Relaxed);
}

fn record_dealloc(size: u64) {
    let _ = THREAD_COUNTERS.try_with(|c| {
        c.deallocs.fetch_add(1, Ordering::Relaxed);
        c.bytes_dealloc.fetch_add(size, Ordering::Relaxed);
        c.live_bytes.fetch_sub(size, Ordering::Relaxed);
    });
    COUNTERS.deallocs.fetch_add(1, Ordering::Relaxed);
    COUNTERS.bytes_dealloc.fetch_add(size, Ordering::Relaxed);
    COUNTERS.live_bytes.fetch_sub(size, Ordering::Relaxed);
}

unsafe impl GlobalAlloc for CountingAllocator {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        let ptr = unsafe { System.alloc(layout) };
        if !ptr.is_null() {
            record_alloc(layout.size() as u64);
        }
        ptr
    }

    unsafe fn dealloc(&self, ptr: *mut u8, layout: Layout) {
        unsafe { System.dealloc(ptr, layout) };
        record_dealloc(layout.size() as u64);
    }

    unsafe fn realloc(&self, ptr: *mut u8, layout: Layout, new_size: usize) -> *mut u8 {
        let new_ptr = unsafe { System.realloc(ptr, layout, new_size) };
        if !new_ptr.is_null() {
            record_dealloc(layout.size() as u64);
            record_alloc(new_size as u64);
        }
        new_ptr
    }
}

#[cfg(not(miri))]
#[global_allocator]
static ALLOCATOR: CountingAllocator = CountingAllocator;

/// Serializa los tests que miden (los contadores son globales). Un lock
/// envenenado por un test que panickeó no debe cascadar: se recupera el
/// guard (el test que falló ya reportó su fallo).
pub static MEASURE_LOCK: Mutex<()> = Mutex::new(());

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Snapshot {
    pub allocs: u64,
    pub deallocs: u64,
    pub bytes_alloc: u64,
    pub live_bytes: u64,
    pub peak_live_bytes: u64,
}

/// Allocation balance on this thread. Use only for single-threaded workloads
/// whose allocations are also released on the same thread. Unlike the process
/// snapshot, this excludes concurrent libtest/harness allocations.
pub fn thread_snapshot() -> Snapshot {
    THREAD_COUNTERS.with(|c| Snapshot {
        allocs: c.allocs.load(Ordering::Relaxed),
        deallocs: c.deallocs.load(Ordering::Relaxed),
        bytes_alloc: c.bytes_alloc.load(Ordering::Relaxed),
        live_bytes: c.live_bytes.load(Ordering::Relaxed),
        peak_live_bytes: c.peak_live_bytes.load(Ordering::Relaxed),
    })
}

pub fn snapshot() -> Snapshot {
    Snapshot {
        allocs: COUNTERS.allocs.load(Ordering::Relaxed),
        deallocs: COUNTERS.deallocs.load(Ordering::Relaxed),
        bytes_alloc: COUNTERS.bytes_alloc.load(Ordering::Relaxed),
        live_bytes: COUNTERS.live_bytes.load(Ordering::Relaxed),
        peak_live_bytes: COUNTERS.peak_live_bytes.load(Ordering::Relaxed),
    }
}

// ---------------------------------------------------------------------------
// Ciclos de trabajo sobre código REAL de nort-browser
// ---------------------------------------------------------------------------

use nort_browser::browser::omnibox;
use nort_browser::resources::policy::{action_for_background_tab, ResourcePressure};
use nort_browser::tabs::manager::TabManager;
use nort_browser::tabs::state::{TabActivity, TabState};

const CORPUS: &[&str] = &[
    "nort://home",
    "https://example.com/a?q=1",
    "example.com",
    "plain search words",
    "javascript:alert(1)",
    "file:///etc/passwd",
    "/local/path",
    "chrome://gpu",
    "mailto:a@b.invalid",
    "\u{202e}evil",
];

/// N ciclos de omnibox (caminos válidos e inválidos). Devuelve (ok, err).
pub fn omnibox_cycles(n: u64) -> (u64, u64) {
    let mut ok = 0;
    let mut err = 0;
    for i in 0..n {
        let input = CORPUS[i as usize % CORPUS.len()];
        match omnibox::resolve(input, true) {
            Ok(_) => ok += 1,
            Err(_) => err += 1,
        }
    }
    (ok, err)
}

/// N ciclos de pestañas + política (insertar, decidir, evictar).
/// Devuelve `(decisiones_de_suspension, violaciones_de_proteccion)`: la
/// segunda debe ser siempre 0 — ninguna pestaña con datos sin guardar
/// puede salir elegida para suspender.
pub fn tabs_policy_cycles(n: u64) -> (u64, u64) {
    let mut decisions = 0;
    let mut violations = 0;
    for cycle in 0..n {
        let mut manager = TabManager::default();
        for id in 0..64u64 {
            let activity = match (id + cycle) % 4 {
                0 => TabActivity::Active,
                1 => TabActivity::Recent,
                2 => TabActivity::Background,
                _ => TabActivity::Suspended,
            };
            let tab = TabState {
                id,
                activity,
                has_unsaved_form_data: id % 8 == 0,
                is_playing_audio: id % 5 == 0,
                has_active_download: id % 7 == 0,
            };
            let _ = manager.insert(tab);
        }
        let pressure = match cycle % 3 {
            0 => ResourcePressure::Normal,
            1 => ResourcePressure::Elevated,
            _ => ResourcePressure::Critical,
        };
        for tab in manager.tabs() {
            if matches!(
                action_for_background_tab(pressure, tab),
                nort_browser::resources::policy::BackgroundAction::ConsiderSuspension
            ) {
                decisions += 1;
                if tab.has_unsaved_form_data {
                    violations += 1;
                }
            }
        }
        // Evict: dejar que el manager caiga (drop) y verificar duplicado.
        debug_assert!(manager.insert(manager.tabs()[0].clone()).is_err());
    }
    (decisions, violations)
}

/// N ciclos de construcción de "filas" de página (parseo sintético) que
/// se sueltan al final de cada ciclo.
pub fn row_churn_cycles(n: u64) -> usize {
    let mut total = 0;
    for i in 0..n {
        let rows: Vec<String> = (0..32u32)
            .map(|row| format!("row-{row} cycle={i} url=https://example.com/{row}"))
            .collect();
        total += rows.iter().map(|r| r.len()).sum::<usize>();
        drop(rows);
    }
    total
}

/// Un número pequeño de ciclos que funciona también bajo Miri (~100× más
/// lento): se usa en los tests interpretados.
pub fn miri_friendly_cycles() -> (u64, u64, u64, u64, usize) {
    let (ok, err) = omnibox_cycles(32);
    let (decisions, violations) = tabs_policy_cycles(8);
    let bytes = row_churn_cycles(8);
    (ok, err, decisions, violations, bytes)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn counters_start_consistent() {
        let _guard = MEASURE_LOCK.lock().unwrap_or_else(|e| e.into_inner());
        let snap = snapshot();
        // En un proceso de test ya habrá allocs del harness, pero
        // deallocs nunca puede superar a allocs ni live puede ser > bytes
        // allocados.
        assert!(snap.deallocs <= snap.allocs);
        assert!(snap.live_bytes <= snap.bytes_alloc);
    }

    #[test]
    fn omnibox_cycles_classify_both_paths() {
        let (ok, err) = omnibox_cycles(200);
        assert!(ok > 0, "sin caminos válidos");
        assert!(err > 0, "sin caminos de error");
        assert_eq!(ok + err, 200);
    }

    #[test]
    fn tabs_policy_protects_user_work() {
        // Ninguna pestaña con datos sin guardar puede ser elegida para
        // suspender, con ninguna presión ni actividad.
        let (decisions, violations) = tabs_policy_cycles(12);
        assert_eq!(violations, 0, "se suspendió trabajo del usuario");
        // Y con presión Normal no se decide nada (ciclos 0,3,6,9).
        assert!(
            decisions > 0,
            "con Elevated/Critical debería haber candidatos"
        );
    }

    #[test]
    fn row_churn_returns_bytes() {
        let bytes = row_churn_cycles(3);
        assert!(bytes > 0);
    }
}
