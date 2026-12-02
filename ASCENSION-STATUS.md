# ASCENSION-STATUS — M0021 + M0022 + M0023 + M0024 · Project ASCENSION

Conversión de los resultados experimentales de CORE-X en mejoras reales
del navegador NORT.

- Repositorio: `https://github.com/ahgrxx-ship-it/nova-browser`
- Rama: `mission-021-024/project-ascension`
- Base seleccionada: `mission-020/core-x-laboratory` (`bfa70c9`, checkpoint
  CORE-X completo) sobre `mission-014/project-beta` (`0ebb6f9`, checkpoint
  "Connected" de Codex: scheduler con prioridades, DPAPI, caché de
  statements, migración de bookmarks).
- Integración selectiva: `origin/mission-018/liquid-ui-opencode`
  (`eb3c54e`, Liquid UI de Kilo) merge-ada en `8cc4742` con 3 conflictos
  resueltos y documentados (ver log).
- Directorio propio: `%USERPROFILE%\Desktop\NORT-CoreX`.
- Kilo: `%USERPROFILE%\Desktop\NORT-OpenCode`. Codex: `%USERPROFILE%\Desktop\nova-browser`.
  No se modifican sus carpetas.
- PR anterior: #18 (CORE-X) — sin fusionar. PR de esta misión: nueva e
  independiente hacia `mission-014/project-beta` (sin fusión automática).

## Reglas operativas

1. Commits y push tras cada bloque funcional. Sin fusiones automáticas de PR.
2. Nada de datos personales, perfiles reales, credenciales ni registros de
   procesos ajenos en artefactos (rutas de usuario redactadas).
3. Hipótesis sin medición se marcan como tales; evidencia antes/después.
4. No ejecutar benchmarks/soak simultáneamente con Kilo o Codex en el
   mismo ordenador (verificar `Get-Process cargo,rustc,cl,link` y CPU).
5. No desactivar sandbox, Site Isolation, TLS ni aceleración gráfica.
6. No presentar objetivos como resultados.
7. Gates por bloque: `cargo fmt --check`, `cargo check --locked`,
   `cargo test --locked`, `clippy -D warnings` (+ CTest/Release cuando
   toque el spike CEF). Toolchain MSVC explícita para crates windows-sys.
8. Clasificación final obligatoria: IMPLEMENTADO / INTEGRADO / PROBADO /
   VERIFICADO / BLOQUEADO.

## Estados por bloque

| # | Bloque | Estado |
|---|--------|--------|
| **M0021 — CORE-X INTEGRATION** | | |
| A1 | Clasificación de resultados CORE-X (aplicables / tras medir / no recomendados / pendientes) | pendiente |
| A2 | Release: Thin LTO + codegen-units=1 medido sobre NORT.exe completo | pendiente |
| A3 | Memoria: with_capacity, buffers, copias, arenas, cachés acotadas | pendiente |
| A4 | Concurrencia: canales acotados, atómicas, orden de locks (coord. scheduler Codex) | pendiente |
| A5 | Seguridad SQLite: re-auditoría + pruebas historial/favoritos/sesiones/perfiles/migración | pendiente |
| A6 | Metodología reproducible de diagnóstico del navegador completo | pendiente |
| **M0022 — NORT NATIVE SYSTEMS** | | |
| B7 | Arquitectura Rust: qué migra de C++ (investigación + implementación selectiva) | pendiente |
| B8 | FFI profesional: ABI/ownership/lifetimes/errores extendidos | pendiente |
| B9 | Windows 11: predeterminado, menú Inicio, Jump Lists, AUMID, DPI, snap, tema | pendiente |
| B10 | Instant Experience: arranque medido por fases + init diferida | pendiente |
| B11 | Temporizadores y energía: hires solo donde toca, eventos > polling | pendiente |
| **M0023 — NORT ZERO WASTE** | | |
| C12 | Auditoría CPU extrema (profiler/ETW; NORT vs Chromium vs DWM) | pendiente |
| C13 | Auditoría RAM extrema (árbol de procesos, handles, COM/GDI/USER) | pendiente |
| C14 | Almacenamiento: SQLite sintético (índices, WAL, transacciones, batching) | pendiente |
| C15 | Recursos: handles, hilos, workers, RAII | pendiente |
| C16 | Multimedia: aceleración, codecs, 1080p60/4K60 (coord. Codex) | pendiente |
| C17 | Objetivos de rendimiento + comparativa Chrome/Edge (perfiles equivalentes) | pendiente |
| **M0024 — NORT QUALITY ASSURANCE** | | |
| D18 | Bug visual urgente: home/superpuestos/blanco/sidebar — causa real en native_shell.cpp | pendiente |
| D19 | Sistema de ventanas: WM_SIZE/MOVE/WINDOWPOSCHANGED/DPICHANGED, reentrada, z-order | pendiente |
| D20 | Pantalla completa (F11, maximizar/restaurar, monitores, sin huecos) | pendiente |
| D21 | Sidebar funcional: burbuja compacta, iconos, zonas de clic, DPI | pendiente |
| D22 | Regresión visual automatizada (capturas del ejecutable real, 15+ escenarios) | pendiente |
| D23 | Pruebas de funcionamiento (arranque, HTTPS, pestañas, omnibox, cierre sin residuales) | pendiente |
| D24 | Stress Engine avanzado (100× maximizar, paneles, pestañas, fullscreen, temas) | pendiente |
| D25 | Soak test ≥ 60 min (CPU, RAM, handles, fallos) | pendiente |
| D26 | Seguridad y CI (fmt/check/clippy/test/audit/CTest/Release/CI CORE-X) | pendiente |
| **ENTREGA** | | |
| E27 | GitHub: evidencia + ASCENSION-STATUS + PR nueva a mission-014/project-beta | pendiente |
| E28 | Build y distribución en `%USERPROFILE%\Desktop\NORT-Builds\M0024-Ascension` | pendiente |
| E29 | Abrir el navegador al terminar (obligatorio) | pendiente |
| E30 | Auditoría final con clasificación 5 estados | pendiente |

## Registro de progreso

- **2026-12-02 · Integración base** — Rama `mission-021-024/project-ascension`
  creada desde `mission-020/core-x-laboratory` (`bfa70c9`): conserva los 13
  commits de CORE-X y, vía `mission-014` (`0ebb6f9`), el checkpoint de Codex
  (scheduler con prioridades justas, límite de reply backlog, DPAPI
  sintético, caché de statements acotada, importación de bookmarks
  transaccional). Fetch verificado: `mission-018/liquid-ui-opencode` avanzó
  de `afef688` a `eb3c54e` (Project Titan: motor Liquid en Rust + pintura
  C++). Merge selectivo de 018 en `8cc4742`: 3 conflictos resueltos —
  (1) `policy/src/lib.rs`: variantes idénticas → HEAD; (2) `CMakeLists.txt`:
  combinado (fuentes liquid de 018 + `package_members_test` de 014 + fallback
  `pwsh`/`powershell.exe`); (3) `profiles.cpp`: versión 018 (superconjunto
  con marcador `NORT.liquid` para perfil experimental aislado). Verificado:
  policy check exit 0 y **42/42 tests verdes** tras la fusión. Declarado
  pendiente: 84 warnings de imports sin usar en los módulos liquid
  (preexistentes de 018). PR #18 de CORE-X permanece abierta sin fusionar.
