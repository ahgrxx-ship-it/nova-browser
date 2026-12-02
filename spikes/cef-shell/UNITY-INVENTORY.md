# UNITY — inventario de ramas y funcionalidades

Base de integración: `mission-050/project-unity`, creada desde
`mission-044/project-leviathan` (`760bc1b`). Referencias remotas guardadas en
`refs/unity/*` tras `fetch` autenticado; no se modificó ninguna rama ajena.

Estados: EXPERIMENTAL · IMPLEMENTADO · INTEGRADO · COMPILADO · VERIFICADO ·
BLOQUEADO · RECHAZADO. En este host solo Rust y los tests C++ puros pueden
llegar a COMPILADO/VERIFICADO; todo Win32/CEF queda INTEGRADO como máximo.

## Ramas

| Rama | Commit revisado | Aporte | Estado | Acción UNITY |
|---|---|---|---|---|
| mission-020/core-x-laboratory | bfa70c99 (ref.) | `tools/corex-profiler`, benchmark-lab, stress-engine, experiments | EXPERIMENTAL | Ya presente en el árbol; no consumido por el navegador |
| mission-021-024/project-ascension | 84e26505 | Base Rust/CEF y contratos | INTEGRADO (ancestro) | Sin acción |
| mission-025/project-eclipse | eb3c54ee | Informes/integración visual anterior | INTEGRADO (ancestro) | Sin acción |
| mission-026/phantom-performance | a49428d7 | Observador Feather: cache `known_own` y backoff 15→30 s | INTEGRADO | Cherry-pick `deed4b4`, `04777f4`; tests policy 55/55 |
| mission-027/fortress-stability | 08571b9 | SQLite WAL/FULL/FK/quick_check + bench de integridad | INTEGRADO | WAL ya en base; ejemplo `integrity_bench.rs` importado |
| mission-028/atlas | f39fb096 | Find bar nativa, búsqueda de pestañas, zoom oficial, cierre determinista | INTEGRADO por features (no por ancestro) | Revisado; equivalentes presentes |
| mission-029/horizon | 00f86970 | TabManager, grupos, espacios, Command Center, Home, menú, sidebar eliminada | VERIFICADO en lo puro | Base de LEVIATHAN |
| mission-030/sentinel | 55181aa0 | QA previo | SUPERADO por M0045 | Sin acción |
| mission-042/atlas-overdrive | 02e1836 | Solo estado/checkpoint | EXPERIMENTAL (docs) | No importado |
| mission-043/chromium-nexus | 7b2702a | Privacy Center (permisos/datos), Recovery Engine, FFI v6, matriz | INTEGRADO (Rust) | Cherry-pick `91454b6`; matriz importada |
| mission-044/project-leviathan | 760bc1b | Home/CSP/wallpaper, Feather en menú, guards, CI | VERIFICADO en lo puro | Base |
| mission-045/sentinel-absolute | eead33d | Arnés QA P0/P1/A/B/C para Windows | INTEGRADO (tests) | Importado `tests/sentinel/` + estado |
| mission-047/phantom-absolute-zero | a10f02c | Handoff/benchmarks; sin código nuevo | EXPERIMENTAL (docs) | Sustituido por M0048 |
| mission-048/phantom-singularity | 618a49e | Ownership/handoff; mismas optimizaciones | INTEGRADO (docs) | Cherry-pick `618a49e` |
| mission-049/fortress-singularity | 7e0e863 | `maintenance.rs` (stats/poda/compact), ownership/handoff | INTEGRADO (Rust) + PROBADO | Cherry-pick `0a58595`, `7e0e863` |
| mission-046/spectre-zero | — | Fetch: `couldn't find remote ref` | NO PUBLICADA | Sin código que integrar |
| mission-039/spectre-engine | — | No verificada; sin referencia remota conocida | BLOQUEADO | Reintentar fetch cuando exista |

## Funcionalidades y consumidores

| Función | Origen | Backend | Consumidor real | Estado |
|---|---|---|---|---|
| TabManager único | Horizon/Atlas | `tab_manager.cpp` | Shell completo | INTEGRADO |
| Home + wallpaper | Horizon/Leviathan | `new_tab.html`, `home.js`, CSP | CEF main frame | INTEGRADO; tests Node |
| Sidebar eliminada | Horizon | `native_shell.cpp` | Ventana | VERIFICADO por guard |
| Feather observador | Phantom | `feather_engine.cpp` + `feather.rs` | Menú/Ajustes | INTEGRADO; medido por Phantom en su build |
| Privacy Center | Nexus | `privacy.rs` + FFI | **Ninguno en C++ todavía** | IMPLEMENTADO; sin UI |
| Recovery Engine | Nexus | `recovery.rs` + FFI | **Ninguno en C++ todavía** | IMPLEMENTADO; sin UI |
| Maintenance | Fortress M0049 | `maintenance.rs` | **Ninguno** | IMPLEMENTADO; sin FFI/UI |
| Sentinel QA | Sentinel | `tests/sentinel/*.py` | Integrador Windows | INTEGRADO; no ejecutado |
| CORE-X tools | OpenCode | `tools/*` | Nadie en runtime | EXPERIMENTAL |
| NORT Shield | Spectre | — | — | NO PUBLICADO |
| Extensiones MV3 | Connected/Nexus | `chrome://extensions` (lab) | Solo apertura | EXPERIMENTAL |

## Hallazgos de integración

- `privacy.rs`, `recovery.rs` y `maintenance.rs` compilan y prueban, pero no
  tienen pantalla ni llamada desde el shell: no deben presentarse como
  funcionalidad de producto.
- El cache `known_own` de Phantom indexa solo por PID. Un PID reutilizado por
  otro proceso podría contarse como propio durante un tick. Es un riesgo de
  métricas, no de seguridad; ver UNITY-BACKLOG.
- Sentinel y Phantom usan el árbol anterior a la eliminación de sidebar; un
  merge completo reintroduciría símbolos prohibidos. Por eso se integran
  commits y archivos, no ramas completas.
- Los hashes de `NORT.exe`/`NORT.dll` de PHANTOM-HANDOFF pertenecen a su build,
  no a esta rama; no se reutilizan como evidencia propia.
