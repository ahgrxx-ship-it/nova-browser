# Mediciones · Misión 013

Estado: en curso; Windows 11, Ryzen 5 3500, GTX 1650 y 8 GB físicos. No se simulan
resultados de 16 GB. Referencias: NORT 0.12 (15cb039), candidato 0.13 (6690d91),
Chrome instalado (versión se registra con los resultados). Motores distintos.

`benchmark_tree.py --load-all` selecciona cada página sintética NORT y espera su
carga real. En Chrome espera las peticiones HTTP y registra el recuento observado.
Las repeticiones incompletas se conservan y se marcan; no se comparan como veinte
páginas cargadas. Perfiles nuevos y separados, sin tocar Chrome personal, sin
limpiar cachés ni cerrar programas ajenos. Una comparación de carga total se
separa de la restauración de una activa y pendientes.

Compromiso privado y suma de working sets se muestran por separado; el working
set puede contar páginas compartidas más de una vez. PrivateUsage ya es compromiso
privado, no otra categoría que sumar. CPU por deltas, PID y fecha de creación,
normalizada cuando se indique. El muestreo de un segundo no es una prueba de
reposo. Los ensayos sintéticos no miden GPU ni vídeo. Se conservan datos crudos y
se publican mediana y rango, incluidos resultados desfavorables.

La prueba de descarga manual SOLO autoriza cerrar las páginas sintéticas propias,
sin contenido editado, llamadas, audio ni descargas. No reutilizarla en perfiles
personales. Respeta el veto real de 30 s y confirma la UI por pestaña; comprueba el
estado Descargada y la petición de red nueva al recuperarla. No llama al motor de
cierre directamente ni introduce un flag de producto para saltar confirmaciones.

Pendientes: comparación multimedia YouTube 1080p60/2160p60 con
códec/resolución equivalentes, presión controlada fuera del PC personal y medidas
de escritura/menú/redimensionado. No se declara mejora de FPS, consumo energético
ni conservación de formularios. La presión real del equipo se registra, no se
fuerza agotando RAM.

## Resultados conservados · 27 de noviembre de 2026

Tres repeticiones por fila, mediana (mínimo–máximo). MiB = 2²⁰ bytes.
CEF 156.0.30 / Chromium 156.0.8078.96; Chrome 158.0.8127.37.
Estos datos corresponden al candidato **6690d91**, no a una beta final.

| Aplicación | Páginas solicitadas / observadas | Compromiso privado MiB | Suma WS MiB | Primera página sintética ms |
|---|---|---|---|---|
| 012-5 | 5 / 5/5/5 | 271.4 (269.2–313.8) | 540.3 (540.1–615.3) | 736.1 (638.2–879.4) |
| 013-5 | 5 / 5/5/5 | 274.5 (271.0–281.2) | 545.0 (541.7–546.2) | 618.1 (564.2–752.6) |
| 012-10 | 10 / 10/10/10 | 412.7 (410.7–414.9) | 823.8 (817.0–827.4) | 541.5 (535.6–763.4) |
| 013-10 | 10 / 10/10/10 | 412.1 (406.9–413.8) | 823.5 (820.3–824.3) | 815.3 (571.0–975.7) |
| 012-20 | 20 / 20/20/20 | 676.3 (661.2–682.9) | 1375.8 (1368.5–1380.2) | 742.7 (536.1–767.1) |
| 013-20 | 20 / 20/20/20 | 685.9 (670.5–689.3) | 1375.6 (1372.1–1389.1) | 634.0 (597.5–744.6) |
| preparado chrome-5 | 5 / 5/5/5 | 318.9 (314.8–361.6) | 693.2 (679.1–746.8) | 933.4 (918.4–997.5) |
| chrome-5 | 5 / 5/5/5 | 434.4 (330.4–655.4) | 910.8 (699.2–1171.0) | 1012.2 (981.6–1526.8) |
| chrome-10 | 10 / 5/10/9 | 454.9 (370.7–758.9) | 992.1 (756.9–1393.7) | 1061.6 (1016.4–1208.4) |
| chrome-20 | 20 / 20/20/20 | 676.2 (643.3–767.1) | 1487.7 (1449.6–1616.5) | 1574.9 (1113.3–2826.2) |

No aparece una reducción relevante entre NORT 0.12 y 0.13 con todas las páginas cargadas; a veinte, el candidato usa algo más. Chrome sin preparación incluye primer inicio; su fila de diez es **incompleta y no comparable**. Solo el caso preparado de cinco terminó: los preparados de diez y veinte quedaron interrumpidos y sin resultados finales; no se sustituyen por cifras favorables. La ventana visible de Chrome es un proxy, no demuestra interfaz utilizable. Las mediciones se hicieron en orden, con carga de fondo no controlada y presión de memoria variable; no demuestran un porcentaje general de ventaja frente a Chrome.

## Descarga manual de páginas sintéticas vacías

Ambas muestras de memoria incluyen el panel abierto. Tras protección de 30 s, cada cierre se confirma por UI; no se autoriza este procedimiento para páginas personales.

| Vistas iniciales | Vistas descargadas | Privado antes MiB | Privado después MiB | Recuperación URL ms |
|---|---|---|---|---|
| 5 | 4 | 263.1 (259.8–269.7) | 185.7 (181.3–187.5) | 77.4 (76.7–85.1) |
| 10 | 9 | 389.5 (385.6–391.7) | 207.0 (203.5–208.7) | 109.0 (79.6–137.2) |
| 20 | 19 | 649.8 (636.8–653.7) | 255.0 (255.0–260.4) | 101.5 (101.3–102.4) |

La reducción corresponde a cerrar vistas, conservando una cargada y metadatos para las restantes. No equivale a mantener todas las páginas activas ni conserva formularios o historial Back/Forward. La recuperación es loopback caliente, no una medición de Google o Internet. El formulario sintético con beforeunload vetó el cierre y conservó su texto en una comprobación negativa independiente.

Los datos crudos incluyen todos los procesos detectados, CPU y presión real. No hay todavía tres repeticiones de vídeo, GPU, reposo estabilizado, presión inducida, latencia de interacción ni validación en 4/16 GB. No se declaran cumplidos los objetivos de M014.
