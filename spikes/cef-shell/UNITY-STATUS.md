# UNITY — estado

Rama: `mission-050/project-unity`, desde `mission-044/project-leviathan`
(`760bc1b`). No se modificó `main` ni ramas de otros agentes. Cambios locales
ajenos (Sync) siguen sin commit.

## Integrado en este bloque

| Commit | Origen | Contenido | Prueba |
|---|---|---|---|
| `c34fd57` | Nexus `91454b6` | `privacy.rs`, `recovery.rs`, FFI v6, auto-recuperación de apertura | policy 51/51 |
| `5532f23` | Sentinel `eead33d` | arnés QA Windows P0/P1/fases A-B-C | importado; no ejecutado |
| `41f28da` | Phantom `deed4b4` | cache de PIDs propios en Feather | policy 55/55 |
| `5e629c8` | Phantom `04777f4` | backoff del observador al minimizar | policy 55/55 |
| `b3fd3ce` | Fortress `0a58595` | `maintenance.rs` (stats, poda, compactación) | policy 55/55 |
| `cbf4149` / `1d04d30` | Fortress/Phantom | handoff y ownership | — |
| docs | Nexus/Fortress | `CHROMIUM-NEXUS-MATRIX.md`, `integrity_bench.rs` | `check --examples` OK |

Conservado de LEVIATHAN: Home con wallpaper persistente y CSP correcta, guards
de sidebar/CSP, Feather en menú/palette, overflow de espacios y preview de
importación. `88624fd` corrige el cache de PIDs de Feather para exigir
`creation_time`, evitando contar un PID reutilizado.

## Verificación ejecutada

- `cargo fmt --check` (policy): OK.
- `cargo check --locked --examples` (policy): OK.
- `cargo test --locked` (policy): **55/55**.
- `cargo test --locked` (raíz): **29/29**.
- `tab_manager`, `menu_layout`, `page_commands`: OK con `-Werror`.
- `home_settings`, `no_sidebar`, `home_csp`: OK.
- Sin compilación ni ejecución Windows/CEF. Sin CI observada. Sin paquete.

## UNITY Quality Gate

**NO SUPERADO.** Faltan compilación del navegador completo, CTest Windows,
Sentinel P0/P1 sobre este candidato y validación funcional de Home/menú/
navegación. El candidato es una base de integración, no una estable.

## Clasificación global

- INTEGRADO y PROBADO: backend Rust (storage, privacy, recovery, maintenance,
  Feather), TabManager y Home como contenido.
- INTEGRADO sin compilar: shell C++ y cambios de menú.
- EXPERIMENTAL: CORE-X tools, extensiones, Connected lab, GameSense sin medición.
- NO PUBLICADO: NORT Shield (ramas de Spectre ausentes).
- BLOQUEADO: build Windows, CI, mediciones reales, instalador.
