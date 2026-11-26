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
