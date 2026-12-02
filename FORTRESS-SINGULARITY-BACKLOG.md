# FORTRESS SINGULARITY — Backlog (priorizado)

## P0 (hecho)
- [x] Índice `idx_visits_url` verificado (EXPLAIN QUERY PLAN, sin SCAN).
- [x] Retención acotada de historial (`prune_visits`).
- [x] Compactación segura (`compact_if_wasteful`) con VACUUM solo en autocommit.
- [x] 56 tests Rust OK.

## P1 (siguiente, mi área)
- [ ] Medir `synchronous`/WAL en el navegador real (no solo bench aislado).
- [ ] Revisar `busy_timeout` y contención bajo concurrencia (Agente 4 scheduler).
- [ ] Caché de statements: confirmar capacidad y hit-rate.
- [ ] Migraciones: prueba de fallo a mitad de migración (rollback).
- [ ] FFI: reducir copias UTF-8/UTF-16 (parche delimitado, acordar con Verde).

## P2 (coordinado)
- [ ] Connected: raza de reapertura y cierre de pestañas (C).
- [ ] Extensiones MV3 reales (D) — no chrome://extensions.
- [ ] Red/TLS/sandbox (G).
- [ ] Google/ChatGPT (H).
- [ ] Instalador/portable/actualización (I).

## Bloqueos
- GUI/CEF no instrumentable aquí sin sesión interactiva.
- Archivos compartidos: no editar sin acuerdo.