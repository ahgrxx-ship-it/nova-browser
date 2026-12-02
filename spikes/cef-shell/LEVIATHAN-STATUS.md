# LEVIATHAN — estado

Rama `mission-044/project-leviathan`, creada desde `mission-029/horizon` en
`00f8697`. No se tocó `main` ni ramas de otros agentes. Los cambios locales
ajenos (Sync/ExtraOrbital en `src/config.rs`, `src/main.rs`, `.env.example`)
se conservaron sin commit.

## Bloques

| Fase | Estado | Evidencia |
|---|---|---|
| A · Auditoría | HECHO | `LEVIATHAN-BACKLOG.md`; revisión de shell C++, TabManager, CEF host, FFI, storage, sessions, urls, downloads, menú y Home. |
| B · Sidebar | HECHO (heredado M0040) | Sin símbolos del panel; guard `no_sidebar` probado. |
| C · Home | HECHO en lo verificable | `OpenHome`, origen sin `/`, wallpaper persistente y saneado; `home_settings_test`. |
| D · Bug hunter | PARCIAL | FFI de storage revisado (tokens, hilo, callbacks); corregidos wallpaper y valores persistidos; riesgos P2 en backlog. |
| E · Zero waste | PARCIAL | Sin temporizadores nuevos; un solo motor Feather; sin dependencias añadidas. |
| F · Rust | AUDITADO | `cargo fmt/check/test --locked` verdes; no se cambió Rust ajeno. |
| G–T | BLOQUEADO / PENDIENTE | Requieren Windows/CEF, Fortress o motores que no existen; ver backlog. |
| N · Menú | MEJORADO | Sección RENDIMIENTO + Feather (fila 40) y comando de palette. |
| AD · Pruebas | HECHO | Node + C++ + Cargo; guard CMake. |
| AE · CI Windows | BLOQUEADO | Sin MSVC/CEF/token de GitHub. CI Linux `leviathan-contracts` añadida para las pruebas puras; no observada. |
| AF · Benchmarks | HECHO (modelo) | `LEVIATHAN-BENCHMARKS.md`; sin cifras de navegador. |

## Cambios de esta sesión

| Commit | Componente | Cambio | Prueba |
|---|---|---|---|
| pendiente | Home | wallpaper WebP persistente, saneado y feedback; URL sin comillas/ángulos | `home_settings_test` |
| pendiente | Menú/Ctrl+K | Feather accesible y sin duplicar el lambda de estadísticas | revisión + C++ tests existentes |
| pendiente | CTest | `home_settings` (Node) y `no_sidebar` (CMake) | ejecutados en Linux |
| pendiente | Informes | backlog, estado, benchmarks, integración | — |

## Límites reales

- El shell Win32/CEF no se compiló ni ejecutó en este host; ningún resultado
  visual se declara verificado.
- `cmake` no venía instalado: se usó 4.5.1 en `/tmp` solo para probar el guard.
- No se leyeron Actions ni PR; no se abrió PR.
- No se usaron datos ni perfiles personales.
