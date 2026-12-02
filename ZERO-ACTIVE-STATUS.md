# ZERO ACTIVE — Estado

- Agente 2 · Rama `mission-052/fortress-zero-active` (base `291dac9`)
- Objetivo: mínimo CPU durante uso ACTIVO (navegación, scroll, escritura, multimedia).
- No es optimización de RAM ni de reposo (Agente 4).

## Hecho (medible, código real)

- Microbench `active_cpu_bench` (ejemplo + fachada pública) sobre las ops SQLite
  del worker en navegación activa. Ver ZERO-ACTIVE-BENCHMARKS.md.
- `Cargo.toml`: crate-type añade `lib` (permite ejemplos/tests; staticlib intacto).
- Verificación: `cargo test` 58/58 · `cargo fmt --check` OK.

## Hallazgo real (CPU evitable)

- `suggest` = 420 µs/op: la operación activa más costosa (escaneo 256+512 con instr).
- `visit` = 1.08 ms/op: dominado por fsync FULL (durabilidad; no reducir sin pruebas).
- `bookmarked` 3 µs, `list` 40 µs: baratos.

## No hecho (requiere GUI/ETW)

- CPU por proceso/hilo, P95/P99, FPS, GPU, YouTube 4K, ChatGPT: pendientes de
  instrumentación (Perfetto/ETW/WPR) y sesión interactiva.

## Siguiente
1. Reducir coste de `suggest` sin perder resultados (índice/caché acotada).
2. Medir visit fsync vs durabilidad (coordinar Fortress).
3. Trazas Chromium por proceso/hilo.