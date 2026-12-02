# docs/corex — Project CORE-X

Documentación técnica de la Misión 020. Todo en esta carpeta es propiedad del
laboratorio CORE-X; no modifica los informes de misiones anteriores.

## Informes

- `final-report.md` — **informe de rendimiento final** (Bloque K): resumen
  ejecutivo, hallazgos con evidencia, recomendaciones para NORT, hipótesis
  no medidas y lecciones de método.
- `architecture-audit.md` — auditoría de arquitectura (Bloque D): mapa de
  proceso/hilos/FFI/módulos.
- `ffi-audit.md` — auditoría FFI Rust↔C++ (Bloque F): 44 checks, 13 firmas.
- `compiler-lab.md` — Compiler Optimization Lab (Bloque G): LTO/CGU/PGO
  medidos con checksums idénticos.
- `windows-lab.md` — Windows Systems Research (Bloque H): timers de alta
  resolución y EcoQoS/prioridad.
- `stress-engine.md` — Stress Engine (Bloque I-1): 4 escenarios de carga
  con veredicto.
- `stability-lab.md` — Stability Lab (Bloque I-2): fugas con allocator
  contador y Miri (UB/carreras).
- `security-audit.md` — Security Audit (Bloque J): RUSTSEC-2026-0459
  corregido + revisión manual de clases clásicas.

## Evidencia

`evidence/` — salidas de profiler, benchmarks, stress runs, Miri y
auditoría (JSON/CSV; nunca perfiles personales — rutas de usuario
redactadas con `%USERPROFILE%`/`%LOCALAPPDATA%`/`%APPDATA%`).

## Estado

Registro de la misión (bloques A–K, log por bloque): `CORE-X-STATUS.md`
en la raíz del repo.
