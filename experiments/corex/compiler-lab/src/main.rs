//! Workload determinista del Compiler Lab.
//!
//! Ejercita el código real de `nort-browser` (omnibox, navegación, pestañas
//! y política de recursos) con una semilla fija, para que cualquier
//! configuración de compilación (LTO, CGU, PGO) produzca exactamente el
//! mismo checksum. Si dos configuraciones no coinciden en checksum, una de
//! ellas cambió el comportamiento y el experimento es inválido.
//!
//! Uso: `corex-workload [entries]` (por defecto 50 000).

use std::time::Instant;

use nort_browser::browser::{navigation::NavigationTarget, omnibox};
use nort_browser::resources::policy::{
    action_for_background_tab, BackgroundAction, ResourcePressure,
};
use nort_browser::tabs::state::{TabActivity, TabState};

/// xorshift64* — suficiente para generar entradas reproducibles sin
/// dependencias externas (rand cambiaría el checksum entre versiones).
struct XorShift(u64);

impl XorShift {
    fn new(seed: u64) -> Self {
        Self(if seed == 0 { 0x9E3779B97F4A7C15 } else { seed })
    }

    fn next(&mut self) -> u64 {
        let mut x = self.0;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        self.0 = x;
        x.wrapping_mul(0x2545F4914F6CDD1D)
    }

    fn below(&mut self, n: u64) -> u64 {
        self.next() % n
    }
}

/// Entradas representativas del uso real: dominios sueltos, URLs completas,
/// búsquedas con espacios, esquemas internos, IPv6, credenciales rechazadas.
const TEMPLATES: &[&str] = &[
    "example.com",
    "https://docs.rs/nort/latest",
    "search words with spaces here",
    "localhost:8080/admin",
    "[::1]:8443/path?a=b",
    "nort://home",
    "file:///C:/temp/x.txt",
    "javascript:alert(1)",
    "https://user:pass@example.com/",
    "sub.domain.example.co.uk/path",
    "192.168.1.1:9090",
    "mailto:someone@example.com",
    "http://example.com/?q=%20encoded",
    "chrome://gpu",
    "plain single word",
    "  padded.example.org  ",
];

const ACTIVITIES: &[TabActivity] = &[
    TabActivity::Active,
    TabActivity::Recent,
    TabActivity::Background,
    TabActivity::Suspended,
    TabActivity::Restoring,
];

const PRESSURES: &[ResourcePressure] = &[
    ResourcePressure::Normal,
    ResourcePressure::Elevated,
    ResourcePressure::Critical,
];

/// Mezcla un hash en el checksum acumulado. Rotaciones distintas por rama
/// para que dos ejecuciones con el mismo recuento de resultados den el mismo
/// valor solo si el orden de los resultados también coincide.
fn mix(checksum: u64, value: u64, rotate: u32) -> u64 {
    checksum.rotate_left(rotate) ^ value
}

fn hash_bytes(seed: u64, bytes: &[u8]) -> u64 {
    let mut h = seed;
    for &b in bytes {
        h = h.wrapping_mul(31).wrapping_add(u64::from(b));
    }
    h
}

fn main() {
    let entries: u64 = std::env::args()
        .nth(1)
        .and_then(|s| s.parse().ok())
        .filter(|&n| n > 0)
        .unwrap_or(50_000);

    let started = Instant::now();
    let mut rng = XorShift::new(0x5EED_C0DE);
    let mut checksum: u64 = 0;
    let mut omnibox_ok: u64 = 0;
    let mut omnibox_err: u64 = 0;
    let mut nav_ok: u64 = 0;
    let mut nav_err: u64 = 0;
    let mut suspension: u64 = 0;

    // Ruta 1 — omnibox: el hot path de la barra de direcciones.
    for _ in 0..entries {
        let template = TEMPLATES[rng.below(TEMPLATES.len() as u64) as usize];
        let google = rng.below(2) == 0;
        match omnibox::resolve(template, google) {
            Ok(url) => {
                omnibox_ok += 1;
                checksum = mix(checksum, hash_bytes(url.len() as u64, url.as_bytes()), 3);
            }
            Err(_) => {
                omnibox_err += 1;
                checksum = mix(checksum, 0xDEAD_BEEF, 5);
            }
        }
    }

    // Ruta 2 — validación de navegación.
    for _ in 0..entries {
        let template = TEMPLATES[rng.below(TEMPLATES.len() as u64) as usize];
        match NavigationTarget::parse(template) {
            Ok(target) => {
                nav_ok += 1;
                checksum = mix(checksum, target.as_str().len() as u64, 7);
            }
            Err(_) => {
                nav_err += 1;
                checksum = mix(checksum, 0xFEED_F00D, 11);
            }
        }
    }

    // Ruta 3 — política de pestañas en segundo plano.
    for _ in 0..entries {
        let tab = TabState {
            id: rng.next(),
            activity: ACTIVITIES[rng.below(ACTIVITIES.len() as u64) as usize],
            has_unsaved_form_data: rng.below(4) == 0,
            is_playing_audio: rng.below(5) == 0,
            has_active_download: rng.below(6) == 0,
        };
        let pressure = PRESSURES[rng.below(PRESSURES.len() as u64) as usize];
        let action = action_for_background_tab(pressure, &tab);
        if action == BackgroundAction::ConsiderSuspension {
            suspension += 1;
        }
        checksum = mix(
            checksum,
            (action == BackgroundAction::ConsiderSuspension) as u64,
            13,
        );
    }

    let elapsed = started.elapsed();
    println!(
        "checksum={checksum:016x} entries={entries} omnibox_ok={omnibox_ok} omnibox_err={omnibox_err} nav_ok={nav_ok} nav_err={nav_err} suspend={suspension} ms={}",
        elapsed.as_millis()
    );
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rng_is_reproducible() {
        let mut a = XorShift::new(0x5EED_C0DE);
        let mut b = XorShift::new(0x5EED_C0DE);
        for _ in 0..64 {
            assert_eq!(a.next(), b.next());
        }
    }

    #[test]
    fn mix_is_order_sensitive() {
        assert_ne!(mix(1, 2, 3), mix(2, 1, 3));
        assert_ne!(mix(1, 2, 3), mix(1, 2, 4));
    }

    #[test]
    fn templates_cover_both_outcomes() {
        // La suite solo es representativa si el omnibox tiene éxitos Y
        // errores con estas plantillas.
        let mut ok = 0;
        let mut err = 0;
        for template in TEMPLATES {
            match omnibox::resolve(template, true) {
                Ok(_) => ok += 1,
                Err(_) => err += 1,
            }
        }
        assert!(ok > 0, "ninguna plantilla resuelve");
        assert!(err > 0, "ninguna plantilla se rechaza");
    }

    #[test]
    fn workload_checksum_is_stable() {
        // Misma semilla y mismo recuento -> mismo checksum. Es la
        // precondición del experimento: si dos builds de la misma fuente
        // difieren, el problema es del compilador, no de la semilla.
        let run = |entries: u64| -> u64 {
            let mut rng = XorShift::new(0x5EED_C0DE);
            let mut checksum: u64 = 0;
            for _ in 0..entries {
                let template = TEMPLATES[rng.below(TEMPLATES.len() as u64) as usize];
                if let Ok(url) = omnibox::resolve(template, true) {
                    checksum = mix(checksum, hash_bytes(url.len() as u64, url.as_bytes()), 3);
                } else {
                    checksum = mix(checksum, 0xDEAD_BEEF, 5);
                }
            }
            checksum
        };
        assert_eq!(run(1_000), run(1_000));
        assert_ne!(run(1_000), run(1_001));
    }
}
