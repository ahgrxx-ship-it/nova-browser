# NORT Project Beta · estado de medición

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
