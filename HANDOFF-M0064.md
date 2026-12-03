# M0064 PHANTOM NEMESIS — Handoff de integración (Agente 4 → Codex)

Rama: `mission-064/phantom-nemesis` HEAD `d1d20d4`. Base integrada: `83e9c05` (mission-068).
Build: `Desktop/nort/build/oblivion-candidate/package`. ctest 18/18 · Rust 68/68.

## Bloques listos para integrar (por archivos)

1. **CPU-TRACE-01** — `src/trace_probe.cpp`:
   - `NORT_TEST_TRACE_CATEGORIES` (override categorías) + `NORT_TEST_TRACE_SECONDS` (1..120).
   - Permite separar scheduler/compositor de stack-sampling y medir perturbación.
   - WPR admin bloqueado (no eludo UAC); CEF trace sin callstacks. Ver `NEMESIS-TRACE-01.md`.

2. **BASELINE-VALIDITY-01** — `tests/benchmark_tree.py` + `tests/test_baseline_validity.py`:
   - Guard: exige ≥1 renderer + 5 páginas completas antes de aceptar CPU; rechaza launcher-only.
   - Regresión aislada launcher-only (sin muestra CPU). Ver `BASELINE-01.md`.

3. **SESSION-REVIEW-01** — `src/session_shape.h` + `tests/session_shape_test.cpp` (de a33c552, Verde)
   + `tests/session_shape_regression_test.cpp` (nuevo, complementario) + `CMakeLists.txt`:
   - Aceptación a33c552 SIN defecto: todo campo persistido rastreado; comparación raw segura.
   - Regresión: reorder, group color, workspace reseed, UTF16 control/surrogate, Capture coste, memoria.

## Resultados baseline (guard verificado)

- NORT idle 0,29–0,68% máquina (mediana 0,57%) · Chrome 0–4% (outlier). Competitivo.
- Sin regresión CPU evitable medida en shell (event-driven). Outliers conservados.

## No tocado

main, perfiles reales, diseño, acceso directo, `cpu_tree_probe.py`, `cef_host.cpp`, permisos, UI, `atlas-nemesis`.

## Siguiente ruta

WPR por función requiere admin (bloqueado). Shell ya óptimo. Siguiente consumidor = Chromium renderer/GPU en cargas reales (necesita permiso). Integrar estos bloques y continuar perfilado con permiso.