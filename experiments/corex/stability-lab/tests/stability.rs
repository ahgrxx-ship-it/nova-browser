//! Tests de estabilidad del Stability Lab.
//!
//! * **Nativos** (`cfg(not(miri))`): comprueban con el allocator
//!   contador que los ciclos de trabajo reales vuelven exactamente al
//!   baseline de `live_bytes`.
//! * **Miri** (`cfg(miri)`): los mismos ciclos sin allocator propio
//!   (Miri los revisa con su detector de fugas al salir) + tests demo
//!   `#[ignore]` que demuestran que Miri detecta carrera, UB y fugas
//!   intencionados. Sin esos demos, una corrida limpia de Miri no
//!   probaría nada: sería un detector que nunca dispara.
//!
//! Todos los tests toman `MEASURE_LOCK`: los contadores son globales y
//! `cargo test` corre en paralelo (lección del Memory Lab).

use corex_stability_lab::*;

#[cfg(not(miri))]
fn lock() -> std::sync::MutexGuard<'static, ()> {
    MEASURE_LOCK.lock().unwrap_or_else(|e| e.into_inner())
}

// ---------------------------------------------------------------------------
// Nativos: fugas con allocator contador
// ---------------------------------------------------------------------------

#[cfg(not(miri))]
#[test]
fn omnibox_cycles_return_to_baseline() {
    let _guard = lock();
    omnibox_cycles(1_000); // warmup
    let before = thread_snapshot();
    let (ok, err) = omnibox_cycles(5_000);
    let after = thread_snapshot();
    assert_eq!(ok + err, 5_000, "ciclos perdidos");
    assert_eq!(
        after.live_bytes,
        before.live_bytes,
        "fuga de {} bytes tras 5000 ciclos omnibox",
        after.live_bytes as i64 - before.live_bytes as i64
    );
    assert!(after.allocs > before.allocs, "no hubo actividad");
}

#[cfg(not(miri))]
#[test]
fn tabs_policy_cycles_return_to_baseline() {
    let _guard = lock();
    let _ = tabs_policy_cycles(50); // warmup
    let before = thread_snapshot();
    let (decisions, violations) = tabs_policy_cycles(500);
    let after = thread_snapshot();
    assert_eq!(violations, 0, "se suspendió trabajo del usuario");
    assert!(decisions > 0, "sin actividad de política");
    assert_eq!(
        after.live_bytes,
        before.live_bytes,
        "fuga de {} bytes tras 500 ciclos de pestañas",
        after.live_bytes as i64 - before.live_bytes as i64
    );
}

#[cfg(not(miri))]
#[test]
fn row_churn_cycles_return_to_baseline() {
    let _guard = lock();
    let _ = row_churn_cycles(200); // warmup
    let before = thread_snapshot();
    let bytes = row_churn_cycles(2_000);
    let after = thread_snapshot();
    assert!(bytes > 0);
    assert_eq!(
        after.live_bytes,
        before.live_bytes,
        "fuga de {} bytes tras 2000 ciclos de filas",
        after.live_bytes as i64 - before.live_bytes as i64
    );
}

#[cfg(not(miri))]
#[test]
fn error_paths_return_to_baseline() {
    let _guard = lock();
    omnibox_cycles(500); // warmup (incluye rutas de error)
    let before = thread_snapshot();
    let (ok, err) = omnibox_cycles(3_000);
    let after = thread_snapshot();
    assert!(err > 0, "sin rutas de error");
    assert!(ok > 0);
    assert_eq!(
        after.live_bytes,
        before.live_bytes,
        "las rutas de error fugan {} bytes",
        after.live_bytes as i64 - before.live_bytes as i64
    );
}

// ---------------------------------------------------------------------------
// Miri: corrida limpia (el detector de fugas de Miri revisa al salir)
// ---------------------------------------------------------------------------

#[cfg(miri)]
#[test]
fn miri_clean_cycles_have_no_leaks() {
    let (ok, err, decisions, violations, bytes) = miri_friendly_cycles();
    assert!(ok > 0, "sin caminos válidos");
    assert!(err > 0, "sin caminos de error");
    assert!(decisions > 0, "sin actividad de política");
    assert_eq!(violations, 0, "se suspendió trabajo del usuario");
    assert!(bytes > 0, "sin actividad de filas");
    // Sin asserts de leak aquí: el detector de fugas de Miri revisa el
    // proceso al salir y hace fallar la corrida si algo quedó vivo.
}

// ---------------------------------------------------------------------------
// Miri: demos de detección (solo existen bajo Miri; `#[ignore]` para que
// la corrida limpia no los ejecute — se corren con `-- --ignored` y
// DEBEN fallar; si pasan, el detector no sirve y la corrida limpia no
// significa nada).
// ---------------------------------------------------------------------------

#[cfg(miri)]
#[test]
#[ignore = "demo: Miri DEBE detectar esta carrera"]
fn miri_detects_data_race() {
    use std::sync::{Arc, Barrier};
    static mut COUNTER: u32 = 0;
    let barrier = Arc::new(Barrier::new(2));
    let other = barrier.clone();
    let handle = std::thread::spawn(move || {
        other.wait();
        // Escritura sin sincronizar en una hebra…
        let value = unsafe { COUNTER };
        unsafe { COUNTER = value.wrapping_add(1) };
    });
    barrier.wait();
    // …y lectura concurrente sin happens-before en la otra: carrera de
    // datos clásica que Miri debe reportar.
    let read = unsafe { COUNTER };
    std::hint::black_box(read);
    handle.join().expect("la hebra no debe panickear");
}

#[cfg(miri)]
#[test]
#[ignore = "demo: Miri DEBE detectar este UB"]
fn miri_detects_out_of_bounds_read() {
    let buffer = Vec::<u8>::with_capacity(4);
    // 64 bytes de "slice" sobre una allocation de 4: lectura fuera de
    // límites.
    let slice = unsafe { std::slice::from_raw_parts(buffer.as_ptr(), 64) };
    let value = unsafe { *slice.get_unchecked(10) };
    std::hint::black_box(value);
}

#[cfg(miri)]
#[test]
#[ignore = "demo: Miri DEBE detectar esta fuga"]
fn miri_detects_leak() {
    let leaked: &'static mut [u8; 4096] = Box::leak(Box::new([0u8; 4096]));
    std::hint::black_box(&mut leaked[0]);
    // Nunca se libera: Miri debe reportar la fuga al salir del proceso.
}

#[cfg(not(miri))]
#[test]
fn thread_counter_detects_retained_allocation() {
    let before = thread_snapshot();
    let buffer = std::hint::black_box(vec![0u8; 4096]);
    let retained = thread_snapshot();
    assert_eq!(retained.live_bytes.wrapping_sub(before.live_bytes), 4096);
    drop(buffer);
    assert_eq!(thread_snapshot().live_bytes, before.live_bytes);
}
