# UNITY — matriz de funcionalidades

Leyenda: **B** backend · **I** interfaz · **P** persistencia · **T** pruebas ·
**C** compilación verificada en este host. Una función sin I y consumidor no es
producto.

| Función | Agente | Commit | Estado | B | I | P | T | C | Limitaciones |
|---|---|---|---|---|---|---|---|---|---|
| Home (logo, buscador, accesos, wallpaper) | Horizon/Verde | 6fd111e, f0e8e8d | PROBADO (contenido) | ✔ | ✔ | ✔ local | ✔ Node | ✘ CEF | Sin render verificado en Windows |
| Menú Liquid por secciones | Horizon/Verde | 9bdd967, 159b825 | INTEGRADO | ✔ | ✔ | — | ✔ geometría | ✘ | Compilar/ver en Windows |
| Sidebar eliminada | Horizon | 9bdd967 | VERIFICADO (guard) | ✔ | — | — | ✔ CMake | ✘ | Guard impide regresión |
| Navegación/omnibox | Atlas | base | INTEGRADO | ✔ | ✔ | historial | ✔ Rust | ✘ | Validación real pendiente |
| Zoom | Atlas/Verde | base + menú | INTEGRADO | ✔ | ✔ | ✘ | ✔ page_commands | ✘ | Sin persistencia por sitio ni atajo global en chrome |
| Pestañas fijadas/dup/reopen/búsqueda | Horizon | base | VERIFICADO (modelo) | ✔ | ✔ | sesión | ✔ C++ | ✘ | — |
| Grupos | Horizon | base | PARCIAL | ✔ | metadato | ✘ | ✔ | ✘ | Plegado visual no implementado |
| Espacios | Horizon | base | PARCIAL | ✔ | menú/palette | ✘ | ✔ | ✘ | Sin SQLite |
| Favoritos/Historial | Atlas | base | INTEGRADO | ✔ | panel | ✔ | parcial | ✘ | — |
| Descargas | Atlas | base | INTEGRADO | ✔ | panel | ✔ | probes | ✘ | — |
| Perfiles | Atlas | base | INTEGRADO | ✔ | diálogo | ✔ | ✘ | ✘ | — |
| Feather | Phantom/Horizon | deed4b4, 04777f4 | INTEGRADO | ✔ | panel | ajustes | ✔ Rust 55/55 | ✘ | PID reuse en cache; métricas por proceso |
| GameSense | Phantom | base | PARCIAL | ✔ | panel | ✔ | ✘ | ✘ | Sin medición propia |
| CORE-X | OpenCode | bfa70c9 | EXPERIMENTAL | tools | CLI | — | ✘ | parcial | Sin consumidor en navegador |
| Connected/Chromium | Nexus | base | PARCIAL | ✔ | chrome:// lab | perfiles | ✘ | ✘ | MV3 sin verificar |
| Extensiones | Connected | base | EXPERIMENTAL | Chrome Runtime | solo abrir | CEF | ✘ | ✘ | Sin instalar/desactivar |
| Privacy Center | Nexus | 91454b6 | IMPLEMENTADO | ✔ Rust | ✘ | ✔ SQLite | ✔ 55/55 | ✔ Rust | Sin FFI C++ ni pantalla |
| Recovery Engine | Nexus | 91454b6 | IMPLEMENTADO | ✔ Rust | ✘ | ✔ archivos | ✔ | ✔ Rust | Sin UI ni política de retención visible |
| Mantenimiento SQLite | Fortress M0049 | 0a58595 | IMPLEMENTADO | ✔ Rust | ✘ | ✔ | ✔ 3 tests | ✔ Rust | Sin FFI ni programación |
| Command Center | Horizon | base | INTEGRADO | ✔ | palette | recientes memoria | ✔ | ✘ | No busca historial/favoritos |
| Focus Mode / Smart Actions / Time Machine | Horizon | — | NO IMPLEMENTADO | ✘ | ✘ | ✘ | ✘ | ✘ | Dependen de persistencia |
| NORT Shield | Spectre | — | NO PUBLICADO | ✘ | ✘ | ✘ | ✘ | ✘ | Rama inexistente al integrar |
| Vista dividida / PiP | — | — | BLOQUEADO | ✘ | ✘ | ✘ | ✘ | ✘ | Sin API CEF compatible |
| Multimedia | Phantom/CEF | base | INTEGRADO | CEF | controles básicos | — | ✘ | ✘ | Sin benchmark 4K |
| Instalador/portable | Atlas | base | EXPERIMENTAL | scripts | Inno | — | scripts | ✘ | Sin paquete de esta rama |

## Regla de producto

Una fila solo puede pasar a VERIFICADO cuando exista compilación Windows del
candidato, prueba funcional y evidencia registrada. Este host no puede cumplir
esa condición para ninguna función Win32/CEF.
