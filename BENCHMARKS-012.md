# Mediciones · Misión 012

Windows 11 x64 build 26200, Ryzen 5 3500 (6 procesadores lógicos), 7,91 GiB RAM,

GTX 1650, controlador 32.0.16.1692. NORT 0.11 binario 8a4912f / Chromium 156;

Chrome 158.0.8127.37. Motores distintos: no atribuir diferencias solo a NORT.

## Método inicial

`spikes/cef-shell/tests/benchmark_tree.py` crea perfiles nuevos aislados y páginas

HTTP sintéticas de igual contenido. Tres repeticiones por caso, sin limpiar la

caché de Windows ni cerrar aplicaciones ajenas. Una instancia de revisión NORT

con Home y cinco pestañas permaneció abierta; no forma parte del árbol medido.

El equipo tiene actividad de fondo no controlada. No son cifras de reposo de laboratorio.

La referencia NORT restaura la sesión; Chrome abre URLs mediante línea de comandos.

Esto compara cargas de arranque diferentes y debe tenerse en cuenta.

Se enumeran descendientes del proceso raíz y se consultan contadores de Windows.

PrivateUsage es compromiso privado, no memoria física ni una categoría adicional

que sumar. La suma de working sets cuenta páginas compartidas varias veces.

CPU se expresa como porcentaje de un núcleo, con deltas por PID+fecha de creación.

Las muestras de CPU son de un segundo tras dos segundos de asentamiento: no

representan consumo prolongado de reposo ni reproducción multimedia.

Ventana: primera ventana visible. UI NORT: controles de dirección y ajustes

habilitados. UI Chrome: solo ventana visible, proxy distinto. Primera página:

título sintético observado, no una medida de primera pintura o latencia de teclado.

No se oculta esta limitación como si fuese una navegación interactiva comprobada.

## Medianas iniciales

| Carga | Pestañas | Título de primera página (ms) | Compromiso privado (MiB) | Suma WS (MiB) | Páginas cargadas |

|---|---:|---:|---:|---:|---:|

| baseline-011-5 | 5 | 740 | 275.0 | 540.3 | 5 |

| baseline-011-10 | 10 | 890 | 410.4 | 819.4 | 10 |

| baseline-011-20 | 20 | 1483 | 676.1 | 1371.5 | 20 |

| baseline-chrome-5 | 5 | 902 | 396.1 | 717.5 | 5 |

| baseline-chrome-10 | 10 | 924 | 453.6 | 965.4 | 9 |

| baseline-chrome-20 | 20 | 1210 | 664.3 | 1465.6 | 18 |

| baseline-011-1 | 1 | 474 | 167.0 | 317.1 | 1 |

| baseline-chrome-1 | 1 | 694 | 297.0 | 532.7 | 1 |

Chrome cargó parcialmente sus pestañas de fondo durante esta ventana de muestra

(medianas 9/10 y 18/20). No son cargas completamente equivalentes ni una

comparación válida de memoria con todas las páginas disponibles.

Los [datos originales](docs/benchmarks/012/) conservan las tres muestras y sus

contadores por proceso. No incluyen páginas, perfiles o credenciales personales.

No se afirma ahorro respecto a Chrome ni mejora de 0.12 antes de medirla.

## Pendiente

Comparación 0.12, Home, latencia real de entrada,

YouTube 1080p/4K con códec y fotogramas perdidos, GPU/decodificación, reposo sostenido

y memoria bajo presión controlada. No se induce presión artificial en el PC del

propietario. Validación de 4 y 16 GB pendiente; no se simulan resultados.

## Primera compilación 0.12 · 8383468

Mismo PC, tres repeticiones por tamaño, perfil Equilibrado, sin exclusiones.
La prueba verificó una página solicitada, metadatos de todas las pestañas,
materialización al seleccionar, regreso sin recarga y cierre conservando URLs,
orden, títulos y selección. Se midieron seis procesos propios en todos los casos.

| Pestañas recordadas | Primera página (ms) | Controles disponibles (ms) | Compromiso privado inicial (MiB) | Páginas cargadas al medir | Activar pendiente (ms) |
|---:|---:|---:|---:|---:|---:|
| 5 | 638 | 554 | 168.0 | 1 | 77 |
| 10 | 618 | 538 | 168.3 | 1 | 76 |
| 20 | 700 | 639 | 166.9 | 1 | 76 |

Para 20 pestañas, 0.11 registró 1483 ms y 676,1 MiB; este candidato, unos 700 ms
y 166,9 MiB. El trabajo difiere: 20 páginas cargadas frente a una cargada y 19
pendientes. Es una reducción del coste de restauración inicial; no se presenta
como ahorro con 20 páginas simultáneamente cargadas ni como ventaja general
frente a Chrome. Muestra pequeña, caché Windows sin vaciar y actividad de fondo.

En 0.12 el título de ventana de una restauración se publica al finalizar la
carga del frame principal; no se adelanta con el título guardado. En 0.11 se
observaba el evento de título. Esta diferencia de hito se declara explícitamente.
Las cifras de activación son de título/fin de carga, no latencia de escritura.

Durante la revisión más larga se observó además un proceso Chromium
`on_device_model.mojom.OnDeviceModelService`, con unos 76,5 MiB privados en una
muestra. El total de NORT aumentó respecto al arranque. Se mantiene incluido en
el árbol observado: no se generaliza el valor inicial a uso prolongado ni se
deshabilitan servicios de seguridad o accesibilidad para mejorar una cifra.
Su activación concreta sigue por investigar.

## Muestra multimedia exploratoria · no benchmark comparativo

Vídeo público de Blender `aqz-KE-bpKQ`, perfil vacío sin cuenta. Cookies
opcionales rechazadas. Ventana 986×713, viewport de vídeo 761×428; se decodifica
la resolución indicada, pero no se presenta en una pantalla 4K nativa.
Tres intervalos consecutivos de dos segundos por condición; no tres ensayos
independientes. La mediana de CPU usa todo el árbol del proceso raíz.

| Resolución recibida | Códec observado | CPU equivalente de un núcleo | CPU / seis procesadores lógicos |
|---|---|---:|---:|
| 1920x1080@60 | av01.0.09M.08 | 146.1% | 24.3% |
| 3840x2160@60 | vp09.00.51.08.01.01.01.01.00 | 84.0% | 14.0% |

Capturas del reproductor: 1080p60 AV1, 0 perdidos de 1953; 2160p60 VP9, 0 de 1921
en las muestras guardadas. Los contadores se reiniciaron al cambiar calidad.
En 4K, un contador Windows del proceso GPU propio registró VideoDecode 76 % y
3D 5 % en una instantánea. No se suma como utilización GPU total ni se convierte
en una mediana. No se obtuvo una medida útil de NVDEC durante AV1.

La [tabla oficial NVIDIA](https://developer.nvidia.com/video-encode-decode-support-matrix)
indica VP9 y H.264 mediante NVDEC en GTX 1650, sin AV1 por hardware. La selección
AV1 en 1080p es compatible con una ruta por software; no se afirma confirmada sin
inspeccionar el decoder. La muestra VP9 sí mostró actividad de VideoDecode del
proceso GPU de NORT. No se cambió ninguna protección ni se forzó otro códec.

No hay ensayos equivalentes de 0.11 y Chrome para estos vídeos. No se atribuye
esta diferencia a una optimización de código 0.12 ni se declara resuelto el
consumo multimedia general. La capacidad H.264 se comprobó después mediante las APIs (apartado siguiente):
la [documentación de Google sobre CEF](https://support.google.com/webdesigner/answer/10043691)
distingue la compilación con códecs propietarios; no se descarga otra versión ni
se habilita una función sujeta a licencias sin verificarla.

### Capacidades declaradas por el motor

Ensayo local ordinario de `canPlayType`, `MediaSource.isTypeSupported` y
`mediaCapabilities.decodingInfo` (1080p60, 8 Mbps), sin puente nativo ni flags:

| Códec | canPlayType | MediaSource | decodingInfo |
|---|---|---|---|
| H.264 avc1.640028 | vacío | false | supported false |
| AAC mp4a.40.2 | vacío | false | no consultado |
| VP9 vp09.00.51.08 | probably | true | supported/smooth/powerEfficient true |
| AV1 av01.0.09M.08 | probably | true | supported/smooth true, powerEfficient false |

Datos en `docs/benchmarks/012/media-capabilities.json`. Reproducción reproducible:
`python spikes/cef-shell/tests/codec_probe.py --output <archivo-nuevo.json>`;
abrir la URL loopback impresa en NORT. El servidor termina tras recibir el informe
(o a los 180 s). No descarga medios, no configura Windows ni exige permisos.
Esta es evidencia de capacidades anunciadas; no demuestra todos los perfiles de
cada códec ni sustituye una prueba real H.264. El build no anuncia H.264/AAC,
lo que puede impedir algunos contenidos y llamadas. Para una futura distribución
con esos códecs hacen falta soporte del proveedor y revisión de licencias;
no se cambia el binario CEF en esta misión.
