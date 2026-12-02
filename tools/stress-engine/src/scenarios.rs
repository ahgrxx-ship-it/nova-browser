//! Escenarios de carga sobre código REAL de `nort-browser`.
//!
//! Cada escenario es una función que itera hasta que se le indica que pare
//! (`stop`), acumulando operaciones en `ops`. Los conteos de éxito/error
//! se devuelven para que el orquestador pueda comprobar que la carga hizo
//! lo esperado (un escenario que falla todo no estresa nada: solo mide el
//! coste de los errores).

use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::Arc;

use nort_browser::browser::omnibox;
use nort_browser::resources::policy::{action_for_background_tab, ResourcePressure};
use nort_browser::tabs::manager::TabManager;
use nort_browser::tabs::state::{TabActivity, TabState};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Scenario {
    /// `omnibox::resolve` con un corpus variado (URL, búsqueda, scheme
    /// inválido, ruta local, unicode, input enorme).
    OmniboxFlood,
    /// Ciclo de vida de pestañas: insertar/evictar + decisión de política.
    TabsPolicy,
    /// Construcción y destrucción de filas de texto (simula parseo de
    /// página); el crecimiento de heap aquí es *esperado* (retención del
    /// allocator), las fugas precisas se miden en stability-lab.
    AllocChurn,
    /// Crear y unir hilos que hacen trabajo real (coste de spawn).
    ThreadChurn,
}

impl Scenario {
    pub fn name(self) -> &'static str {
        match self {
            Scenario::OmniboxFlood => "omnibox-flood",
            Scenario::TabsPolicy => "tabs-policy",
            Scenario::AllocChurn => "alloc-churn",
            Scenario::ThreadChurn => "thread-churn",
        }
    }

    pub fn parse(value: &str) -> Option<Self> {
        match value {
            "omnibox-flood" => Some(Scenario::OmniboxFlood),
            "tabs-policy" => Some(Scenario::TabsPolicy),
            "alloc-churn" => Some(Scenario::AllocChurn),
            "thread-churn" => Some(Scenario::ThreadChurn),
            "all" => None, // lo maneja el CLI
            _ => None,
        }
    }

    pub fn all() -> [Scenario; 4] {
        [
            Scenario::OmniboxFlood,
            Scenario::TabsPolicy,
            Scenario::AllocChurn,
            Scenario::ThreadChurn,
        ]
    }

    /// `true` si el crecimiento de heap del proceso es esperado para este
    /// escenario (el allocator no devuelve memoria al SO); el veredicto de
    /// memoria entonces solo mira handles y no flaggea crecimiento.
    pub fn heap_growth_expected(self) -> bool {
        matches!(self, Scenario::AllocChurn)
    }
}

/// Corpus determinista: cubre los caminos reales del omnibox.
const OMNIBOX_CORPUS: &[&str] = &[
    "nort://home",
    "https://example.com/path?q=1",
    "example.com",
    "search term with spaces",
    "javascript:alert(1)",
    "file:///c:/windows/system32",
    "ftp://files.example.org/pub",
    "/local/path/rejected",
    "chrome://gpu",
    "http://[::1]:8080/",
    "data:text/html,<b>x</b>",
    "https://user:pass@host.invalid/",
    "\u{202e}evil.exe",
    "mailto:someone@example.com",
    "not a url at all",
    "https://example.com/very/long/path/that/keeps/going/and/going?q=1&q=2",
];

#[derive(Debug, Default)]
pub struct Counters {
    pub ops: AtomicU64,
    pub ok: AtomicU64,
    pub err: AtomicU64,
}

impl Counters {
    pub fn snapshot(&self) -> (u64, u64, u64) {
        (
            self.ops.load(Ordering::Relaxed),
            self.ok.load(Ordering::Relaxed),
            self.err.load(Ordering::Relaxed),
        )
    }
}

fn tab(id: u64, activity: TabActivity) -> TabState {
    TabState {
        id,
        activity,
        has_unsaved_form_data: false,
        is_playing_audio: false,
        has_active_download: false,
    }
}

/// Itera un escenario hasta que `stop` esté en `true`.
pub fn worker(
    scenario: Scenario,
    stop: Arc<AtomicBool>,
    counters: Arc<Counters>,
    thread_index: u64,
) {
    let mut local_ops = 0u64;
    let mut local_ok = 0u64;
    let mut local_err = 0u64;
    let mut index = thread_index;

    while !stop.load(Ordering::Relaxed) {
        match scenario {
            Scenario::OmniboxFlood => {
                let input = OMNIBOX_CORPUS[(index as usize) % OMNIBOX_CORPUS.len()];
                match omnibox::resolve(input, true) {
                    Ok(_) => local_ok += 1,
                    Err(_) => local_err += 1,
                }
            }
            Scenario::TabsPolicy => {
                // Ciclo: manager con hasta ~256 pestañas, política por cada
                // una, y evicción parcial (simula cierre de pestañas).
                let mut manager = TabManager::default();
                let activities = [
                    TabActivity::Active,
                    TabActivity::Recent,
                    TabActivity::Background,
                    TabActivity::Suspended,
                ];
                for id in 0..256u64 {
                    let activity = activities[((id + index) % 4) as usize];
                    let _ = manager.insert(tab(id, activity));
                }
                let pressures = [
                    ResourcePressure::Normal,
                    ResourcePressure::Elevated,
                    ResourcePressure::Critical,
                ];
                let pressure = pressures[(index % 3) as usize];
                let mut decisions = 0u64;
                for t in manager.tabs() {
                    if matches!(
                        action_for_background_tab(pressure, t),
                        nort_browser::resources::policy::BackgroundAction::ConsiderSuspension
                    ) {
                        decisions += 1;
                    }
                }
                // El resultado debe ser coherente: con presión Normal nunca
                // se considera suspender; con Elevated/Critical, algunas.
                if pressure == ResourcePressure::Normal && decisions != 0 {
                    local_err += 1;
                } else {
                    local_ok += 1;
                }
                local_ops += manager.len() as u64;
                if index.is_multiple_of(7) {
                    // Insert duplicado debe fallar siempre.
                    if manager.insert(tab(0, TabActivity::Background)).is_err() {
                        local_ok += 1;
                    } else {
                        local_err += 1;
                    }
                }
            }
            Scenario::AllocChurn => {
                // ~64 "filas" de texto por iteración, como un parseo de
                // tabla de resultados de búsqueda.
                let mut rows: Vec<String> = Vec::with_capacity(64);
                for row in 0..64u64 {
                    rows.push(format!(
                        "row-{row} title={} url=https://example.com/{row} snippet=lorem ipsum dolor sit amet",
                        row * 31 % 97
                    ));
                }
                let total: usize = rows.iter().map(|r| r.len()).sum();
                if total > 0 {
                    local_ok += 1;
                } else {
                    local_err += 1;
                }
                drop(rows);
            }
            Scenario::ThreadChurn => {
                // Un hilo hijo que hace trabajo real; medir el coste de
                // spawn/join sostenido.
                let child = std::thread::spawn(move || {
                    let mut ok = 0u64;
                    for i in 0..256u64 {
                        let input =
                            OMNIBOX_CORPUS[(i + thread_index) as usize % OMNIBOX_CORPUS.len()];
                        if omnibox::resolve(input, false).is_ok() {
                            ok += 1;
                        }
                    }
                    ok
                });
                match child.join() {
                    Ok(ok) if ok > 0 => local_ok += 1,
                    _ => local_err += 1,
                }
            }
        }
        local_ops += 1;
        index = index.wrapping_add(1);
    }

    counters.ops.fetch_add(local_ops, Ordering::Relaxed);
    counters.ok.fetch_add(local_ok, Ordering::Relaxed);
    counters.err.fetch_add(local_err, Ordering::Relaxed);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn scenario_names_are_unique_and_parse_roundtrip() {
        for scenario in Scenario::all() {
            assert_eq!(Scenario::parse(scenario.name()), Some(scenario));
        }
        assert_eq!(Scenario::parse("all"), None);
        assert_eq!(Scenario::parse("nope"), None);
    }

    #[test]
    fn only_alloc_churn_expects_heap_growth() {
        let expected: Vec<&str> = Scenario::all()
            .iter()
            .filter(|s| s.heap_growth_expected())
            .map(|s| s.name())
            .collect();
        assert_eq!(expected, vec!["alloc-churn"]);
    }

    #[test]
    fn omnibox_worker_makes_progress_until_stopped() {
        let stop = Arc::new(AtomicBool::new(false));
        let counters = Arc::new(Counters::default());
        let handle = {
            let stop = stop.clone();
            let counters = counters.clone();
            std::thread::spawn(move || worker(Scenario::OmniboxFlood, stop, counters, 0))
        };
        std::thread::sleep(std::time::Duration::from_millis(20));
        stop.store(true, Ordering::Relaxed);
        handle.join().expect("el worker no debe panickear");
        let (ops, ok, err) = counters.snapshot();
        assert!(ops > 0, "el worker no hizo trabajo en 20 ms");
        assert_eq!(ok + err, ops, "cada op debe clasificarse");
    }

    #[test]
    fn worker_with_stop_already_set_does_nothing() {
        let stop = Arc::new(AtomicBool::new(true));
        let counters = Arc::new(Counters::default());
        worker(Scenario::TabsPolicy, stop, counters.clone(), 0);
        let (ops, _, _) = counters.snapshot();
        assert_eq!(ops, 0, "con stop puesto no debe acumular nada");
    }

    #[test]
    fn omnibox_corpus_hits_both_outcomes() {
        let mut ok = 0;
        let mut err = 0;
        for input in OMNIBOX_CORPUS {
            match omnibox::resolve(input, true) {
                Ok(_) => ok += 1,
                Err(_) => err += 1,
            }
        }
        assert!(ok > 0, "el corpus no cubrió ningún camino válido");
        assert!(err > 0, "el corpus no cubrió ningún camino de error");
    }

    #[test]
    fn tabs_policy_consistency_rule_holds() {
        // La misma regla que el worker verifica en cada iteración.
        let pressures = [
            (ResourcePressure::Normal, 0usize),
            (ResourcePressure::Elevated, 1),
            (ResourcePressure::Critical, 1),
        ];
        for (pressure, expect_maybe) in pressures {
            let mut manager = TabManager::default();
            for id in 0..64u64 {
                let activity = if id % 2 == 0 {
                    TabActivity::Background
                } else {
                    TabActivity::Active
                };
                let _ = manager.insert(tab(id, activity));
            }
            let decisions = manager
                .tabs()
                .iter()
                .filter(|t| {
                    matches!(
                        action_for_background_tab(pressure, t),
                        nort_browser::resources::policy::BackgroundAction::ConsiderSuspension
                    )
                })
                .count();
            if pressure == ResourcePressure::Normal {
                assert_eq!(decisions, 0);
            } else if expect_maybe == 1 {
                assert!(decisions > 0, "con {pressure:?} debería haber candidatos");
            }
        }
    }
}
