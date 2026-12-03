# PROJECT LIMITLESS SINGULARITY — arquitectura y matriz de coste

## 1. Forma actual (confirmada leyendo el código)

```
Win32 NativeShell        chrome GDI/Liquid, Home host, menú, paleta
   │  BrowserCommands (interfaz)
CefHost                  handlers CEF, pestañas, paneles, Feather, Library
   │                         │ BrowserData (FFI, serial por petición)
TabManager (UI thread)       │
                             ▼
                   north-spike-policy (Rust, un worker propietario de SQLite)
                   storage · sessions · privacy · recovery · maintenance
                   downloads · migration · feather · scheduler
                             │
                   SQLite WAL + synchronous=FULL + quick_check
```

No hay sondeo en ningún sitio del camino caliente:

- El worker avisa al shell con `PostMessageW` (`BrowserData::kReplyMessage`);
  el shell drena con `nort_storage_poll` cuando llega el mensaje. Cero
  temporizadores de refresco.
- Home no tiene `setInterval` ni `requestAnimationFrame` (verificado por
  búsqueda en `resources/`).
- Feather/GameSense usan un único temporizador de 5 s **solo con el panel
  abierto**.
- La única espera activa del código es de los tests (`sleep(5ms)` en
  `storage_ffi.rs`), no del producto.

## 2. Matriz de coste por componente propio

| Componente | Responsabilidad | Reposo | Navegación | Coste conocido | Frecuencia | Depende de | Trabajo redundante | Potencial |
|---|---|---|---|---|---|---|---|---|
| `NativeShell` | Ventana, chrome, layout, entrada | 0 (solo eventos) | Repintado de chrome en resize/foco/carga | Sin medir | Eventos | Win32, Liquid | Ninguno detectado | Bajo |
| `CefHost` | Handlers CEF, pestañas, paneles | 0 | Eventos de carga/título/permiso | Sin medir | Eventos | CEF, BrowserData | `RefreshActive` + `SaveSession` por activación | Medio (sesión) |
| `TabManager` | Único dueño de pestañas/grupos/espacios | 0 | O(pestañas) al cambiar | Sin medir | Eventos | — | Ninguno | Bajo |
| `BrowserData` | FFI tipada, serial y cola | 0 | 1 petición por evento de datos | Sin medir | Eventos | worker | Ninguno | Bajo |
| worker Rust | Persistencia y consultas | 0 (bloqueado en canal) | Inserta visita/consulta | 0,155 ms sugerencia; 2,26 ms inventario 20k | Eventos | SQLite | Ninguno | Bajo |
| `storage.rs` | Historial, favoritos, paginación | 0 | Escritura por navegación (1 fsync) | `Store::open` 37–46 ms/100k | Por navegación | SQLite | — | Medio (agrupar escrituras) |
| `sessions.rs` | Sesión de hasta 64 pestañas | 0 | Guardado al activar pestaña | Sin medir | Por activación | SQLite | JSON completo aunque cambie solo `active` | Medio |
| `privacy.rs` | Permisos, inventario, borrado | 0 | Consulta puntual | 2,26 ms/20k inventario | Al abrir panel | SQLite | — | Bajo |
| `recovery.rs` | Copias y arranque seguro | 0 | `quick_check` al abrir | 37–46 ms/100k | 1 por arranque | SQLite | — | Bajo (no tocar durabilidad) |
| `maintenance.rs` | Poda y compactación | 0 | 1 consulta por arranque | Sin medir (semanal) | Semanal | SQLite | — | Bajo |
| `downloads.rs` | Descargas y transferencias | 0 | Por evento | Sin medir | Eventos | CEF/FFI | — | Bajo |
| `feather.rs` | Muestreo de recursos | 0 | Cada 5 s con panel abierto | Sin medir | 0,2 Hz | Win32 | — | Bajo |
| Liquid (`liquid_paint`) | Dibujo del chrome | 0 | En cada `WM_PAINT` | Sin medir | Eventos | GDI | Repintado de tira completa si cambia una pestaña | Medio |
| Home (`home.js`) | Página de inicio | 0 | Al mostrarse | Sin medir | Carga | CEF | Ninguno (sin timers) | Bajo |
| Library / Privacy / Command Center | Ventanas bajo demanda | 0 (no existen cerradas) | Consulta al abrir | Búsqueda rara 70–81 ms/100k | Bajo demanda | FFI | — | Medio (FTS si crece) |
| CEF/Chromium | Render, media, red | ~0 con ventana oculta | Dominante | **Sin medir** | Continuo | — | — | Alto, pero no es nuestro código |

Conclusión de la matriz: **el coste propio en reposo es cero por diseño**
(worker bloqueado, sin timers, paneles bajo demanda). El 30,1 % de YouTube, si
es sostenido, pertenece a Chromium (render/decode/composición) o a un bucle que
solo se ve con ETW. Atribuirlo a nuestros módulos sin medirlo sería inventar.

## 3. Decisiones tomadas en esta misión

1. **La visibilidad windowed la gobierna la ventana nativa, no `WasHidden`.**
   `CefBrowserHost::WasHidden` está documentado como exclusivo de windowless
   rendering; NORT usa `SetAsChild`. La ruta oficial es ocultar/mostrar el
   contenedor y dejar que el rastreador de oclusión de Chromium pare la
   composición al minimizar. El intento de usar `WasHidden` se retiró en
   `3b1f954`: era inerte y no se demostró ningún efecto. Queda como hipótesis a
   verificar con ETW que la oclusión nativa detiene el trabajo en pestañas
   ocultas; si no lo hace, la palanca sería el `HWND`, no la API.
2. **Una sola autoridad por dato** (se mantiene la tabla de UNITY): pestañas en
   `TabManager`, sesión en `sessions.rs`, historial en `storage.rs`. No se crean
   copias nuevas; los paneles leen por FFI y no cachean estado propio.
3. **Notificación por evento, nunca por sondeo.** Se descartó cualquier
   temporizador de refresco al añadir funciones nuevas.
4. **Consultas acotadas antes que índices grandes.** Sugerencias: dos barridos
   con `LIMIT` y corte a 8, en lugar de una unión ordenada. Inventario: grupo
   por host indexado. Se evita duplicar texto en disco (columnas `haystack` o
   FTS) porque la búsqueda es puntual, no por tecla.
5. **No se toca la puerta de integridad** (`quick_check`, `synchronous=FULL`,
   `secure_delete`) para mejorar cifras. 37–46 ms por arranque es un precio
   aceptado y documentado.
6. **Rust se queda donde ya está** (persistencia y lógica de datos); no se migra
   C++ a Rust: no hay ganancia demostrable y sí riesgo de ABI y de sandbox.

## 4. Bloques sin trabajo posible aquí

- **Atlas, CORE-X, Phantom, Fortress, Connected, Instant, Time Machine**: son
  líneas de trabajo de otros agentes sobre esta misma base; esta rama no las
  duplica. Cualquier cambio suyo debe integrarse antes de medir el navegador
  completo.
- **NORT Shield**: las ramas de Spectre no existen en el remoto; no se simula.
- **Sentinel / ETW / WPA**: requieren Windows; el script de medición queda listo
  para que Codex lo ejecute.
