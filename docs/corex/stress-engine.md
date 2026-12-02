# CORE-X · Bloque I (1/2) — Stress Engine

Fecha: 2026-12-02 · Rama `mission-020/core-x-laboratory`
Herramienta: `tools/stress-engine/` (`corex-stress`)

## Pregunta

¿Se degrada `nort-browser` bajo carga sostenida? Un navegador que
pierde throughput o acumula recursos en los primeros minutos de uso es
un problema que los tests unitarios (microsegundos, sin estado entre
ejecuciones) no pueden ver.

## Metodología

Cuatro escenarios sobre **código real** del crate raíz (no un
sustituto):

| escenario | qué ejercita | unidad de `ops` |
|-----------|--------------|-----------------|
| `omnibox-flood` | `omnibox::resolve` con corpus de 16 entradas (URL, búsqueda, schemes inválidos, rutas locales, RTL) — 50 % OK / 50 % error | 1 resolve |
| `tabs-policy` | `TabManager` insert/evict ×256 + `action_for_background_tab` + comprobación de duplicados | decisiones de pestaña |
| `alloc-churn` | 64 "filas" de página construidas y soltadas por iteración (parseo sintético) | lote de 64 filas |
| `thread-churn` | spawn+join de un hilo que hace 256 resolves reales | 1 spawn/join |

- 15 s por escenario, 4 hilos, muestra de salud cada 500 ms (30
  muestras): working set, bytes privados y **handles** del proceso
  (`GetProcessMemoryInfo`, `GetProcessHandleCount`).
- **Ventanas de throughput**: Δops/Δt entre muestras consecutivas.
  Degradación = última ventana vs mediana de la primera mitad.
- **Veredicto con umbrales testeados** (`analysis.rs`, con tests de
  datos sintéticos): FAIL = degradación > 50 % o handles +2000;
  SUSPECT = degradación > 20 %, handles +500, o working set +16 MiB con
  pendiente > 512 KiB/s (solo si el escenario no espera crecimiento).

Evidencia: `docs/corex/evidence/stress-engine-report.json`
(`corex-stress-engine/1`, con las 30 ventanas crudas por escenario).

## Resultados (15 s × 4 escenarios, 4 hilos)

| escenario | throughput | working set | handles | degradación | veredicto |
|-----------|-----------:|------------:|--------:|------------:|-----------|
| `omnibox-flood` | **9 961 212 ops/s** (149,6 M ops) | 4,9 → 5,0 MiB (+0,1; 1,5 KiB/s) | 66 → 69 (+3) | 0,0 % | **Pass** |
| `tabs-policy` | 68 261 226 ops/s (1 024,6 M) | 5,0 → 5,5 MiB (+0,5; 6,2 KiB/s) | 69 → 69 (+0) | 0,0 % | **Pass** |
| `alloc-churn` | 330 326 ops/s (4,96 M) | 5,5 → 5,6 MiB (+0,1; 1,6 KiB/s) | 69 → 69 (+0) | 0,0 % | **Pass** |
| `thread-churn` | **12 662 spawns/s** (190 138) | 5,6 → 5,7 MiB (+0,1; 4,7 KiB/s) | 72 → 73 (+1) | 0,0 % | **Pass** |

## Hallazgos

**1. Sin degradación ni fugas en 15 s de carga intensiva.** Working set
plano (pendiente ≤ 6,2 KiB/s — esto es ~0,006 %/s del total), handles
prácticamente constantes (+0…+3, ruido de la propia DLL), degradación
0,0 % en las 30 ventanas de los 4 escenarios. El código real de
omnibox/política/pestañas no muestra creep.

**2. `thread-churn` sostiene ~3 100 spawns+joins por hilo por segundo**
con trabajo real dentro (256 resolves/hijo). El coste de crear hilos
nativos no es un cuello de botella para el patrón de uso de NORT
(worker storage + puntuales).

**3. `omnibox::resolve` rinde ~10 M de resolves/s por proceso** con un
corpus que parte el tráfico 50/50 entre éxito y error — el camino de
error cuesta lo mismo que el válido (no hay ramas "baratas" de error
que estén frenando el camino común, ni viceversa).

### Límites y cautelas declaradas

- **15 s por escenario**: cubre arranque y estabilización, no horas de
  uso. Un leak de 1 KiB/minuto no se vería aquí (lo cubre el
  Stability Lab con allocator contador, delta exacto 0).
- `alloc-churn` espera crecimiento de heap (el allocator no devuelve
  memoria al SO): su working set se reporta pero no se flaggea; la
  detección precisa de fugas es del Bloque I-2.
- Sesión compartida (CPU ~46 % de fondo al lanzar): los porcentajes de
  throughput son de esta máquina y este estado de carga.
- `ops` tiene unidades distintas por escenario (tabla de arriba):
  comparar throughput entre escenarios no tiene sentido, solo dentro
  del mismo escenario entre corridas.

## Lecciones de método (encontradas con las pruebas)

1. **Un test de "parada" con la bandera mal puesta congela todo**: el
   primer test de `worker` creaba `stop = false` mientras el comentario
   decía "ya estaba en true" → bucle infinito que colgó la corrida de
   clippy/test (timeout a los 900 s). Dividido en dos tests con las dos
   direcciones (`progress_until_stopped` y `already_set_does_nothing`).
2. **La mediana de un número par debe promediar los centrales**: la
   primera versión tomaba el elemento superior (110 en vez de 105) y el
   test sintético de degradación falló — exactamente el tipo de error
   que los tests unitarios con datos inventados están para cazar.
3. **Umbrales de veredicto con tests**: `verdict()` es puro y se probó
   con datos sintéticos (60 % → Fail, 30 % → Suspect, crecimiento de
   heap esperado → no flag). Un veredicto no testeable es una opinión.

## Artefactos

| Archivo | Qué es |
|---------|--------|
| `tools/stress-engine/src/scenarios.rs` | 4 escenarios + reglas de coherencia (+5 tests) |
| `tools/stress-engine/src/health.rs` | muestreo Win32 (WS/privados/handles) (+2 tests) |
| `tools/stress-engine/src/analysis.rs` | pendientes, degradación, veredicto (+9 tests) |
| `tools/stress-engine/src/main.rs` | CLI y orquestación (+4 tests) |
| `docs/corex/evidence/stress-engine-report.json` | evidencia con ventanas crudas |
