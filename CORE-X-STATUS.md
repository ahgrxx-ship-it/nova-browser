# CORE-X-STATUS — Misión 020 · Project CORE-X

Laboratorio de ingeniería de sistemas avanzada y rendimiento de NORT.
Rama: `mission-020/core-x-laboratory` (base: `mission-014/project-beta`).
Directorio independiente: `C:\Users\Admin\Desktop\NORT-CoreX`.
Propietario: OpenCode. No se modifican las carpetas de Kilo (`NORT-OpenCode`) ni Codex (`nova-browser`).

## Entorno verificado (1 dic 2026)

- `gh` autenticado como `ahgrxx-ship-it` (scope `repo`, `workflow`).
- Remoto: `https://github.com/ahgrxx-ship-it/nova-browser.git`.
- Rust: toolchain fijada `1.100.1` (rust-toolchain.toml); GNU activa por defecto en el host,
  toolchain `1.100.1-x86_64-pc-windows-msvc` instalada. `cargo`/`rustup` en `~\.cargo\bin`
  (no en el PATH de sesión; se añade por sesión, sin tocar la instalación global).
- `cargo` 1.100.1 / `rustc` 1.100.1 operativos dentro del repo.
- Los paquetes raíz (`nort-browser`) son Rust puro con `serde`; el puente C++ vive en
  `spikes/cef-shell/`. CI base (`rust.yml`) ejecuta fmt/check/test en raíz.
- `src/diagnostics/` está vacío (solo esqueleto). No hay profiler propio todavía.

## Estructura de entrega (directorios propios)

- `tools/corex-profiler/` — NORT CoreX Profiler (CLI independiente).
- `tools/benchmark-lab/` — Benchmark Lab reproducible.
- `tools/stress-engine/` — Stress Engine.
- `experiments/corex/` — prototipos y experimentos de optimización.
- `docs/corex/` — auditoría, informes y evidencia.
- `.github/workflows/corex.yml` — CI propio (aditivo; no se toca `rust.yml`).

## Reglas operativas

1. Commits y push tras cada bloque funcional. Sin fusiones automáticas.
2. Nada de datos personales, perfiles reales ni credenciales en artefactos.
3. Hipótesis sin medición se marcan como hipótesis; evidencia antes/después.
4. No ejecutar benchmarks intensivos simultáneamente con Kilo/Codex (coordinar por este archivo).
5. No desactivar sandbox, Site Isolation, TLS ni flags de seguridad en ningún experimento.
6. Pruebas: `cargo fmt --check`, `cargo check --locked`, `cargo test --locked`
   (raíz) y los checks equivalentes de cada crate en `tools/`.

## Bloques de trabajo

| # | Bloque | Estado |
|---|--------|--------|
| A | Andamiaje, registro de estado, checkpoint inicial | hecho |
| B | CoreX Profiler v1 (snapshot, árbol, muestreo, JSON/CSV) | hecho |
| C | Benchmark Lab (escenarios, réplicas, mediana/dispersión) | pendiente |
| D | Auditoría de arquitectura (mapa proceso/hilos/FFI/módulos) | pendiente |
| E | Rust Memory Lab y Concurrency Lab (prototipos aislados) | pendiente |
| F | Auditoría FFI Rust↔C++ con pruebas de tamaño/alineación | pendiente |
| G | Compiler Optimization Lab (LTO/CGU/PGO medido) | pendiente |
| H | Windows Systems Research (EcoQoS, throttling, waitable timers) | pendiente |
| I | Stress Engine + Stability Lab (Miri, fugas, carreras) | pendiente |
| J | Security Audit de dependencias/`unsafe`/rutas | pendiente |
| K | Informe de rendimiento final + PR a `mission-014/project-beta` | pendiente |

## Registro de progreso

- **2026-12-01 · Bloque A** — Clone independiente en `NORT-CoreX`, rama
  `mission-020/core-x-laboratory` creada desde `origin/mission-014/project-beta`
  (0ebb6f9). Entorno de compilación verificado (Rust 1.100.1, MSVC presente).
  Registro creado. Checkpoint inicial subido.
- **2026-12-01 · Bloque B** — `tools/corex-profiler/` CLI completo
  (`snapshot` | `watch`, filtros `--pid/--name`, `--tree`, `--json`, `--csv`,
  `--interval-ms` ≥50, `--duration-sec` ≥1, `--top`, `--no-windows`).
  Colección Win32 con handles RAII (Toolhelp32 + OpenProcess con fallback de
  derechos), identidad `(pid, creation_time)` anti-reutilización de PID,
  CPU% normalizado a capacidad total, I/O en bytes/s, redacción de rutas de
  usuario, CSV incremental con flush por muestra, JSON `corex-profiler/1`.
  29 pruebas (20 unit + 5 CLI + 4 live Win32) en verde; `cargo fmt --check`,
  `cargo check --locked` y `cargo test --locked` de raíz en verde.
  Evidencia viva: `docs/corex/evidence/corex-profiler-{snapshot,watch}.{json,csv}`
  — snapshot 201 procesos en 13–17 ms; watch 10 muestras/5 s, auto-coste
  medio 0.52% de capacidad.
  Correcciones encontradas con las pruebas (evidencia antes/después):
  (1) parser CLI no consumía valores de flags; (2) raíces huérfanas no se
  marcaban y el árbol no se ordenaba en raíces; (3) suma flotante vacía
  imprimía `-0.0%`; (4) métricas ilegibles mostraban `0` fabricado → ahora
  `None`/`-` en todas partes.
