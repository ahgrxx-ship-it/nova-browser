# NORT Project Beta · estado de medición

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
