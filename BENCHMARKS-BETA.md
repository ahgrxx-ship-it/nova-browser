# NORT Project Beta · estado de medición

Preparación gráfica adicional: MotionMark 1.3.2 se abrió y anunció objetivo de
144 fps en este monitor, con ventana sin maximizar. No se pulsó Run Benchmark,
no hay puntuación ni comparación válida. La captura de 20 s cubrió arranque/
introducción, no la batería MotionMark; se conserva localmente. No se modificó
la frecuencia de pantalla. Igualar objetivo de frames, viewport, carga y códec
en una comparación futura; esta observación no explica por sí sola la diferencia
de CPU entre navegadores.

## Preview 2 · diagnóstico inicial de CPU

`tests/cpu_tree_probe.py` observa solo el árbol del PID NORT seleccionado y
sus hilos, mediante contadores Windows y durante un intervalo limitado. No
recoge URLs, argumentos, nombres de procesos externos ni pilas. Conserva el
identificador de creación de procesos/hilos y marca cohortes cambiantes. Los
procesos de vida menor que el intervalo pueden quedar fuera, incluso con
extremos estables. No identifica funciones calientes ni trabajo completado.

Una observación Home aislada de 10,03 s en Preview 2 dio 0,1557 % de la capacidad
total de seis procesadores lógicos, con cohortes estables: proceso raíz 0,1298 %,
otro proceso propio 0,0260 %. Datos numéricos completos en
`docs/benchmarks/beta/preview2-home-cpu.json`. No hay tres repeticiones ni
comparación equivalente; no demuestra CPU sostenida de vídeo/MotionMark.

Se intentó una traza de inicio de 20 s usando las opciones oficiales de
[Chromium 156](https://github.com/chromium/chromium/blob/156.0.8078.109/components/tracing/common/tracing_switches.cc),
sin flags inseguros y únicamente con perfil temporal de prueba. No apareció
archivo de traza, tampoco después del cierre normal. El bloque posterior sí
produjo una traza JSON mediante CefBeginTracing/CefEndTracing: ver
FEATHER-ENGINE.md y `docs/benchmarks/beta/preview2-cef-trace-summary.json`.
Los spans inclusivos se solapan y el propio profiler consume CPU; no inferir
sumas de consumo ni la causa de MotionMark a partir de esa captura de Home.

## Preview 1 · 50 pestañas pendientes · 30-11-2026

Datos: `docs/benchmarks/beta/preview1-pending50-idle.json`, binario local basado
en 53ffebb, CEF 156.0.32. Tres repeticiones sintéticas loopback: una página
cargada y 49 pendientes; selección bajo demanda y conservación del orden
aprobadas. Mediana de memoria privada 166,92 MiB (166,02–168,30), working set
310,86 MiB (309,27–316,45). Primera petición sintética mediana 492,22 ms;
activación bajo demanda 76,28 ms. Arranque con cachés del sistema disponibles,
no arranque frío ni disponibilidad completa de todas las páginas.

CPU en reposo por capacidad de toda la máquina: 0,3645 %, 0,0694 % y 0,0174 %.
La segunda muestra cambió de cohorte de procesos y **no representa CPU completa**;
no se presenta una mediana de esas tres como resultado válido. Incluso las
cohortes estables pueden omitir procesos de vida menor que el intervalo.
Otros programas del propietario seguían abiertos; condiciones no controladas.
No demuestra los objetivos generales de CPU, ni ahorro frente a Chrome.

Preview 2 incorpora Omnibox; esta medición no se le atribuye automáticamente.
Su diagnóstico chrome://gpu informa GTX 1650, ANGLE D3D11, composición y
Video Decode acelerados, GPU sandboxed. Falta medir códec/decodificador real,
fotogramas y CPU por trabajo en vídeo/MotionMark. No hay límites de CPU ni
reducciones de calidad implementados.

No existe todavía una compilación Beta medida. Los objetivos de M014 son metas,
no resultados. La referencia conservada está en [BENCHMARKS-013.md](BENCHMARKS-013.md)
y `docs/benchmarks/013/`, incluidos los resultados desfavorables e incompletos.

- Equipo medido: Windows 11, Ryzen 5 3500, GTX 1650, aproximadamente 8 GB físicos.
- Referencias: NORT 0.12 (15cb039), candidato 0.13 (6690d91) y Chrome 158.0.8127.37.
- Tres repeticiones de 5/10/20 páginas sintéticas cargadas en cada NORT. No se
  demuestra reducción relevante de memoria de 0.13 frente a 0.12 en esa carga.
- Descarga manual de vistas: resultados separados, conservando una vista cargada
  y URL/título/orden para las demás. No comparar ese estado con todas las páginas
  activas de otro navegador como si fueran cargas equivalentes.
- Chrome preparado: solo cinco páginas terminó. Diez/veinte preparados quedaron
  interrumpidos. El conjunto inicial de diez tuvo repeticiones incompletas.

La siguiente medición se ejecutará después de cerrar Foundation, con el commit y
binario identificados: arranque caliente/frío separados, 5/10/20 cargadas,
50 pendientes dentro del límite actual de 64, recuperación y reposo. Vídeo solo
se comparará con códec/resolución/frecuencia iguales. Edge, Brave y Firefox se
incluirán si están disponibles, con perfiles aislados y sin instalar globalmente.

Registrar todo el árbol de procesos, privado/working set por separado, CPU por
deltas, presión real y datos crudos. GPU, disco, latencia y fotogramas perdidos
quedan pendientes hasta contar con una captura fiable. Tres repeticiones cuando
sea viable; publicar mediana y rango. No hay resultados de 4/16 GB ni ventajas de
GameSense en FPS verificadas. No generar presión agotando el PC del propietario.
