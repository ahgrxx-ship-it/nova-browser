# PROJECT LIMITLESS SINGULARITY — benchmarks

Regla: cada cifra tiene comando y procedencia. Lo no ejecutado se marca como
pendiente. No se suman porcentajes de rutas distintas.

## A. Laboratorio (Linux, este host)

```bash
export PATH="$HOME/.cargo/bin:$PATH"
cd spikes/cef-shell/policy
cargo test --locked -- --nocapture
```

| Ruta real del navegador | Antes | Después | Ganancia | Test |
|---|---|---|---|---|
| Inventario de privacidad, 20.000 visitas | 112,7 ms | **2,26 ms** | ~50× | `privacy::inventory_and_clear_scale_to_a_busy_profile` |
| Borrado de un sitio, 10.000 visitas | 80,3 ms | **17,2 ms** | ~4,7× | el mismo |
| Sugerencias del palette, 768 candidatos | 1,13 ms | **0,155 ms** | ~7,3× | `storage::suggestion_window_stays_bounded_and_allocation_light` |

Las tres filas de codificación y la de avisos salen de `cargo test` (perfil de
test, sin optimizar): valen para comparar antes/después dentro del mismo perfil,
no como cifra del binario Release. La siguiente palanca real sería serializar las
listas grandes sin el árbol intermedio de `serde_json::Value`, pero cambia el
camino de respuesta que consume `BrowserData`; queda fuera de este alcance
(`storage_ffi.rs`) hasta que el integrador lo decida.

Equivalencia, no solo velocidad:

- `storage::suggestion_rewrite_matches_the_previous_query_exactly` ejecuta la
  consulta anterior como referencia y exige los mismos `(id, url, title)` en el
  mismo orden para cinco términos, incluidos duplicados entre favoritos e
  historial y URLs que no son web.
- `tests/session_shape_test.cpp` demuestra que la forma de sesión detecta cada
  campo persistido (título, URL, pin, grupo, plegado, renombrado de grupo,
  activa, alta, baja, espacio) y mide su comparación: **1,68 µs** por llamada con
  64 pestañas, 8 grupos y 3 espacios (200.000 rondas, `-O2`). El trabajo que se
  evita al saltarse la serialización (`CefListValue`/`CefDictionaryValue` +
  `CefWriteJSON`) no se puede medir en este entorno: no se publica como ahorro.

Costes medidos que se conservan a propósito:

| Ruta | Medida | Por qué se conserva |
|---|---|---|
| Reapertura de perfil con 100.000 visitas (`quick_check` + migraciones) | 37–46 ms | Es la puerta de integridad; quitarla cambiaría durabilidad por cifras |
| Búsqueda de un término raro en 100.000 visitas | 70–81 ms | Una vez por búsqueda pulsada, en el worker; `lower()` por fila es el 60 % del coste |
| Mantenimiento semanal con 100.000 visitas: poda a 50.000 | 143 ms, 0 bytes liberados en el archivo (páginas reutilizables) |
| El mismo mantenimiento: `compact_if_wasteful` justo después | VACUUM en 73 ms sobre 14,7 MB con 1.710 páginas libres |
| Avisos del worker para una ráfaga de 128 respuestas | 128 avisos | **1 aviso** (misma carga, `reply_burst_posts_coalesced_wakeups`) |
| Codificación de una página de biblioteca (50 filas, 7,7 KB) | 552 µs (perfil de test, sin optimizar) | — |
| Codificación de la lista de permisos (2.048 filas, 173 KB) | 17,3 ms (perfil de test) | — |
| Sobre base de una respuesta (`serial`/`ok`) | 623 ns (perfil de test) | — |
| Caché de permisos al arrancar (2.048 filas de 5.000) | 11,05 ms | Subió desde 7,16 ms al priorizar los BLOCK dentro de la ventana; 4 ms una vez por arranque a cambio de no perder un bloque antiguo. Sigue incompleta por encima de 2.048 bloques (L-10) |

Interpretación honesta: son milisegundos del worker o de una acción puntual, no
del hilo de render. No explican el 30,1 % de YouTube y no se presentan como si
lo hicieran.

## B. Navegador completo (Windows, pendiente de Codex)

Script listo: `tests/bench/windows_cpu.ps1`.

```powershell
# desde spikes\cef-shell, con el build Release ya empaquetado
.\tests\bench\windows_cpu.ps1 -Exe .\build\Release\nort.exe -Scenario youtube -Seconds 90
.\tests\bench\windows_cpu.ps1 -Scenario idle -Seconds 120
.\tests\bench\windows_cpu.ps1 -Scenario startup
```

Qué mide: árbol completo (proceso padre + renderers + GPU + red), CPU por
segundo en porcentaje de la máquina y de los núcleos, memoria privada y working
set, tiempo hasta la primera ventana. Con `wpr.exe` presente añade un ETL con
perfiles CPU/GPU/FileIO para WPA.

Protocolo para que las cifras sean comparables:

1. Cerrar todo lo demás; equipo en el mismo plan de energía.
2. Dos pasadas por escenario; publicar la mediana, no la mejor.
3. Mismo vídeo y misma resolución (el script usa Big Buck Bunny 1080p).
4. Anotar versión del build y si el perfil tenía la caché en frío.
5. Para A/B de nuestros cambios: mismo equipo, misma sesión, alternando builds.

Objetivo declarado: CPU sostenida por debajo del 15 % de la máquina con YouTube
y acercarse al 5–10 %. El 30,1 % de referencia **no se ha reproducido en este
entorno**; la primera tarea en Windows es medirlo con este script para tener una
base propia.

## C. Qué esperar de cada cambio (hipótesis a validar, no resultado)

| Cambio | Efecto esperado | Cómo se comprueba |
|---|---|---|
| `WasHidden` (retirado) | Se esperaba menos CPU con pestañas ocultas; el SDK lo limita a windowless rendering y NORT es windowed, así que no hay efecto que medir | Retirado en `3b1f954`; no se publica como ahorro |
| Ruta windowed oficial (hipótesis) | Ocultar el contenedor y minimizar la ventana ya detienen composición vía oclusión nativa de Chromium | Medir CPU del árbol con 5 pestañas pesadas y vídeo en la primera, antes y después de minimizar; si no baja al minimizar, hay trabajo ajeno a la oclusión y se documenta |
| Sugerencias sin ordenar | Menos latencia del palette y menos CPU del worker al escribir | medir `suggest` en Rust (ya hecho) y perceptualmente en Windows |

Nada de esto se afirma como medido en el navegador: falta ejecutarlo.

## D. Codificación directa de listas grandes (M0070)

Antes, toda respuesta se construía como `serde_json::Value` y después se
escribía a texto: cada fila pagaba un objeto con claves de tipo `String`.
Las tres listas grandes (`rows` de historial/marcadores, `sites` del inventario
y `permissions_list`) ahora serializan sus filas tipadas directamente.

| Documento | Árbol intermedio | Directo | Bytes |
|---|---|---|---|
| Lista de permisos, 2.048 filas | 17,2 ms | **9,3 ms** | 173.013 en ambos |

Mismo documento byte a byte (la prueba parsea las dos salidas y las compara), y
una prueba FFI nueva conduce `History` y `PrivacyList` de extremo a extremo para
comprobar que el shell sigue encontrando `serial`, `ok`, `rows`/`permissions_list`
y las cinco claves de texto de cada fila. Perfil de pruebas, no Release.
