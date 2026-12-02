# FORTRESS — Handoff permanente

## Último checkpoint
- Rama: `mission-049/fortress-singularity`
- Commit: `0a58595` (código+docs) + este handoff
- Build previo verificado: `NORT-Builds/M0027-Fortress/build/package`
- SHA256 NORT.dll `079EA9DEBFE10B63D8B8AAEB7D066B87483335A901D24599E7E2D3ACB5E166CD`
- SHA256 NORT.exe `9C24850C74B223CC019E2631FCC5B29EC177812D27161538F9EB3EC1E69C8EEF`

## Cambios
- `maintenance.rs`: stats, prune_visits, compact_if_wasteful + 3 tests.
- `storage.rs`: `Row.id` pub(crate) (test).
- Docs: SINGULARITY-STATUS/BACKLOG/BENCHMARKS, OWNERSHIP.

## Pruebas
- Rust 56/56 · fmt OK. (CTest 5/5 del checkpoint previo; sin cambios C++).

## Reproducir build
Ver PHANTOM-STATUS.md (mismos comandos CMake/CEF).

## Errores conocidos
- Raza reapertura ciclo2 y cierre Connected (GUI/CEF).
- cargo gnu sin gcc → usar msvc bajo vcvars.

## Próxima tarea
1. Medir WAL/synchronous en navegador real.
2. Prueba de migración fallida (rollback).
3. Parche FFI delimitado (UTF-16) acordado con Verde.
4. BLOQUE C/D con instrumentación CEF.

## Todo en GitHub
Rama pusheada. No tocar main. No force-push.