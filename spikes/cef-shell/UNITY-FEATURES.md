# UNITY — matriz de funcionalidades

Leyenda: **B** backend · **I** interfaz · **P** persistencia · **T** pruebas ·
**C** compilación verificada en este host. Una función sin I y consumidor no es
producto.

| Función | Agente | Commit | Estado | B | I | P | T | C | Limitaciones |
|---|---|---|---|---|---|---|---|---|---|
| Home (logo, buscador, accesos borrables, wallpaper) | Horizon/Verde/UNITY | 6fd111e, f0e8e8d | PROBADO (contenido) | ✔ | ✔ | ✔ local | ✔ Node | ✘ CEF | Borrado en dos pasos; sin render verificado en Windows |
| Menú Liquid por secciones | Horizon/Verde | 9bdd967, 159b825 | INTEGRADO | ✔ | ✔ | — | ✔ geometría | ✘ | Compilar/ver en Windows |
| Sidebar eliminada | Horizon | 9bdd967 | VERIFICADO (guard) | ✔ | — | — | ✔ CMake | ✘ | Guard impide regresión |
| Navegación/omnibox | Atlas | base | INTEGRADO | ✔ | ✔ | historial | ✔ Rust | ✘ | Validación real pendiente |
| Zoom | Atlas/Verde | base + bdda850 | INTEGRADO | ✔ | ✔ menú/palette | ✔ por host | ✔ Rust 56 + page_commands | ✘ | Falta atajo global con foco en chrome runtime |
| Pestañas fijadas/dup/reopen/búsqueda | Horizon | base | VERIFICADO (modelo) | ✔ | ✔ | sesión | ✔ C++ | ✘ | — |
| Grupos | Horizon | base | PARCIAL | ✔ | metadato | ✘ | ✔ | ✘ | Plegado visual no implementado |
| Espacios | Horizon | base | PARCIAL | ✔ | menú/palette | ✘ | ✔ | ✘ | Sin SQLite |
| Favoritos/Historial | Atlas | base | INTEGRADO | ✔ | panel | ✔ | parcial | ✘ | — |
| Descargas | Atlas | base | INTEGRADO | ✔ | panel | ✔ | probes | ✘ | — |
| Perfiles | Atlas | base | INTEGRADO | ✔ | diálogo | ✔ | ✘ | ✘ | — |
| Feather | Phantom/Horizon | deed4b4, 04777f4 | INTEGRADO | ✔ | panel | ajustes | ✔ Rust 55/55 | ✘ | PID reuse en cache; métricas por proceso |
| GameSense | Phantom | base | PARCIAL | ✔ EcoQoS + veto de restauración | panel | ✔ | ✘ | ✘ | Consumido en el motor; sin medición propia |
| CORE-X | OpenCode | bfa70c9 | EXPERIMENTAL | tools | CLI | — | ✘ | parcial | Sin consumidor en navegador |
| Connected/Chromium | Nexus | base | PARCIAL | ✔ | chrome:// lab | perfiles | ✘ | ✘ | MV3 sin verificar |
| Extensiones | Connected | base | LIMITADO POR CEF | Chrome Runtime | solo abrir chrome://extensions | `--load-extension` al arrancar | ✘ | ✘ | CEF 156 eliminó `LoadExtension`: no hay API de instalar/listar en caliente |
| Privacy Center | Nexus/UNITY | 91454b6, dd11f09 | INTEGRADO | ✔ Rust + `CefPermissionHandler` | ✔ panel | ✔ SQLite | ✔ 56/56 + contrato + compila | ✘ | Permisos aplicados a cámara/micrófono/ubicación/notificaciones; sin probar en ejecución |
| Recovery Engine | Nexus/UNITY | 91454b6, dd11f09 | INTEGRADO | ✔ Rust | ✔ panel (copia) | ✔ archivos | ✔ 56/56 | ✘ | Restauración automática al abrir; sin restaurar en caliente |
| Mantenimiento SQLite | Fortress/UNITY | 0a58595, dd11f09 | INTEGRADO | ✔ Rust | ✔ panel | ✔ | ✔ 56/56 | ✘ | Poda/compactación manuales; sin programación automática |
| Command Center | Horizon/UNITY | base | INTEGRADO | ✔ | palette | recientes memoria | ✔ | ✘ | Busca historial y favoritos (asíncrono); sin ver en Windows |
| Focus Mode / Smart Actions / Time Machine | Horizon | — | NO IMPLEMENTADO | ✘ | ✘ | ✘ | ✘ | ✘ | Dependen de persistencia |
| NORT Shield | Spectre | — | NO PUBLICADO | ✘ | ✘ | ✘ | ✘ | ✘ | Rama inexistente al integrar |
| Vista dividida / PiP | — | — | BLOQUEADO | ✘ | ✘ | ✘ | ✘ | ✘ | Sin API CEF compatible |
| Multimedia | Phantom/CEF | base | INTEGRADO | CEF | controles básicos | — | ✘ | ✘ | Sin benchmark 4K |
| Instalador/portable | Atlas | base | EXPERIMENTAL | scripts | Inno | — | scripts | ✘ | Sin paquete de esta rama |

## Regla de producto

Una fila solo puede pasar a VERIFICADO cuando exista compilación Windows del
candidato, prueba funcional y evidencia registrada. Este host no puede cumplir
esa condición para ninguna función Win32/CEF.
