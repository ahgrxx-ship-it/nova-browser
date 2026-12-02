# PHANTOM — Handoff de emergencia

## Último checkpoint

- Rama: `mission-047/phantom-absolute-zero`
- Commit: `7b2702a` (publicado en origin)
- Build: `Desktop/NORT-Builds/M0027-Fortress/build/package`
- SHA256 NORT.dll `079EA9DEBFE10B63D8B8AAEB7D066B87483335A901D24599E7E2D3ACB5E166CD`
- SHA256 NORT.exe `9C24850C74B223CC019E2631FCC5B29EC177812D27161538F9EB3EC1E69C8EEF`

## Cambios implementados

- Fortress: SQLite v6 (WAL/FULL/FK/quick_check), Recovery Engine (backups acotados,
  `.corrupt`), Privacy Center (permisos/inventario/borrado), auto-recuperación FFI.
- Nexus: matriz de compatibilidad real.
- Docs: PHANTOM-STATUS, ABSOLUTE-ZERO-STATUS/BENCHMARKS, ATLAS-OVERDRIVE-STATUS.

## Pruebas

- Aprobadas: Rust 53/53, CTest 5/5, audit 0 vulns.
- Pendientes: CPU/ETW, memoria, arranque, latencias, Feather/GameSense por RAM.

## Errores conocidos

- Raza de reapertura de perfil (ciclo 2) y cierre Connected: requieren instrumentación GUI/CEF.
- `cargo` target gnu falla (sin gcc); usar `--target x86_64-pc-windows-msvc` bajo vcvars.

## Dependencias

- CMake 3.31.6 (VS Build Tools), CEF 156.0.32 (M0026-Phantom), MSVC 14.44, Rust 1.100 msvc.

## Reproducir build

Ver PHANTOM-STATUS.md (comandos exactos).

## Próxima tarea concreta

1. Medir CPU reposo/navegación con ETW/WPR por proceso/hilo.
2. Instrumentar Instant Engine (proceso→omnibox→primera interacción).
3. Validar Feather/GameSense con perfiles sintéticos y RAM 4/8/16/32 GB.
4. Integrar selectivamente Verde/Sentinel/Spectre/Fortress; mantener candidato compilable.

## No dejar cambios solo en local

Todo está en origin (rama `mission-047/phantom-absolute-zero`). Artefactos y hashes en
`NORT-Builds/M0027-Fortress/`.