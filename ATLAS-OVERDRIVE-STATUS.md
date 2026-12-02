# ATLAS OVERDRIVE — Estado (integración temporal)

- Rama integradora temporal: `mission-047/phantom-absolute-zero` (desde `7b2702a`).
- Base común: `mission-028/atlas` fusionada; incluye Fortress (SQLite v6, recovery,
  privacy) y Nexus (matriz de compatibilidad).
- No se fusiona en `main`.

## Candidato compilable

- Build CEF Release en `NORT-Builds/M0027-Fortress/build/package`.
- CTest 5/5 · Rust 53 tests · audit 0 vulns.

## Integración pendiente (revisar antes de incorporar)

- Verde (LEVIATHAN): sidebar defectuosa, Home, espacio lateral, menús, Horizon.
- Sentinel: CI Windows.
- Spectre/Fantasmita 2: NORT Shield (medir init/memoria/por-solicitud; no duplicar).
- Fortress: ya integrado (v6).

## Regla

- No incorporar ramas completas sin inspección. Mantener un candidato compilable.