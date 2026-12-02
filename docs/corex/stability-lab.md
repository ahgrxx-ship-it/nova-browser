# CORE-X · Bloque I (2/2) — Stability Lab (fugas + Miri)

Fecha: 2026-12-02 · Rama `mission-020/core-x-laboratory`
Herramienta: `experiments/corex/stability-lab/`

## Pregunta

¿El código real de NORT **fuga memoria** o contiene **UB/carreras** que
los tests normales no ven? El Stress Engine (I-1) mide el working set
del SO, que es grueso y con ruido de allocator; aquí se mide el heap
lógico del proceso con precisión de byte, y se verifica el código
interpretado con Miri.

## Metodología

### Fugas (nativo)

- `#[global_allocator]` contador (`src/lib.rs`): cuenta allocs,
  deallocs, bytes en vivo y pico. **Bajo Miri se desactiva** (`cfg(not(miri))`)
  — en su lugar actúa el detector de fugas integrado de Miri.
- Protocolo: warmup → `baseline` → N ciclos de trabajo real → `after`;
  entre baseline y after **sin allocations propias** (todo en una hebra,
  sin prints). Éxito = `after.live_bytes == baseline.live_bytes`
  exactamente.
- Los tests que miden toman `MEASURE_LOCK` (contadores globales +
  `cargo test` en paralelo — lección del Memory Lab).
- `stability-runner` hace lo mismo a escala grande y escribe la
  evidencia.

### Miri (interpretado)

- Toolchain: `nightly-x86_64-pc-windows-gnu` + `miri` (instalada para
  la misión; el repo fija 1.100.1 stable — Miri requiere nightly).
- **Corrida limpia**: mismos ciclos (versión reducida) sin UB conocido.
- **Demos de detección** (`#[cfg(miri)] #[ignore]`): tres tests con
  defectos **intencionados** que DEBEN hacer fallar la corrida. Sin
  ellos, una corrida limpia no probaría nada: sería un detector que
  nunca dispara. Se ejecutan uno por uno (Miri aborta el proceso en la
  primera detección).

Evidencia:
`docs/corex/evidence/stability-lab-report.json` (nativo) y
`docs/corex/evidence/stability-miri-report.json` (Miri).

## Resultados — fugas (nativo)

`stability-runner`: 20 000 ciclos omnibox + 5 000 pestañas/política +
5 000 lotes de filas = **30 000 ciclos en 42 ms**:

| métrica | valor |
|---------|-------:|
| `live_bytes` baseline → after | **1 197 → 1 197 (delta 0 B)** |
| allocs / deallocs | **254 000 / 254 000** |
| pico de heap en vivo | 4 269 B |
| omnibox ok / err | 10 000 / 10 000 |
| decisiones de política / violaciones de protección | 31 665 / **0** |
| veredicto | **PASS** |

4 tests de integración (omnibox, pestañas, filas, rutas de error) y 4
unitarios en verde — todos con delta exacto 0, no con tolerancias.

**El heap vuelve exactamente al baseline tras 254 000 allocs**: ni una
fuga en los caminos de éxito, de error, de política ni de construcción
de cadenas.

## Resultados — Miri

| corrida | comando | exit | resultado |
|---------|---------|-----:|-----------|
| limpia | `cargo +nightly miri test --locked` | **0** | 4 unit + 1 integración PASS, 3 demos ignorados — **sin UB, carreras ni fugas** |
| demo carrera | `-- --ignored miri_detects_data_race` | **1** | `Undefined Behavior: Data race detected between non-atomic write and non-atomic read` |
| demo OOB | `-- --ignored miri_detects_out_of_bounds_read` | **1** | `Undefined Behavior: constructing invalid value of type &[u8]: dangling reference (beyond the bounds of its allocation)` |
| demo fuga | `-- --ignored miri_detects_leak` | **1** | `memory leaked: alloc49212 (Rust heap, size: 4096)` — detectada en el teardown, no en el assert |

**3/3 detectores verificados**: el detector de carreras de Miri, su
validación de punteros y su revisión de fugas disparan exactamente
como deben. Con eso, la corrida limpia es evidencia con sentido: el
código real (omnibox, pestañas, política, filas) pasa interpretado sin
ninguna de las tres clases de defecto.

### Límites declarados

- **Miri no cubre la FFI con CEF** (no hay shims de Win32 en el camino
  del navegador real); los caminos interpretados son Rust puro. La FFI
  queda para el Bloque F (hecho, 44/44) y, si se necesita UB en vivo,
  requeriría sanitizer sobre el binario real (no hecho, declarado).
- **Los tests con sleeps/deadlines del Concurrency Lab no son aptos
  para Miri** (no soporta esperas reales); allí la evidencia es la
  corrida ×5 de los litmus (Bloque E).
- Escala: bajo Miri los ciclos son pequeños (~32-8 por tipo, Miri es
  ~100× más lento); la escala grande la da el runner nativo (30 000
  ciclos, delta 0).
- Una corrida de Miri por comando (Miri es determinista salvo
  `-Zmiri-seed`; no se repitió con semillas distintas).
- `peak_live_bytes` (4 269 B) incluye el ruido propio del harness
  dentro de la ventana; el número que importa es el delta final.

## Lecciones de método

1. **Un detector hay que demostrarlo que dispara**: los 3 demos
   intencionados convierten "corrida limpia" en evidencia; sin ellos,
   "0 fallos" solo diría que nadie miró.
2. **El test con la bandera de parada mal puesta** (I-1) reforzó la
   regla de que un test de control debe probar las dos direcciones.
3. **Allocator contador vs working set**: el Stress Engine vio
   working set plano a escala de MiB; el contador ve bytes exactos.
   Son complementarios: el SO para la tendencia, el contador para la
   prueba.

## Artefactos

| Archivo | Qué es |
|---------|--------|
| `experiments/corex/stability-lab/src/lib.rs` | allocator contador + ciclos reales (+4 tests) |
| `experiments/corex/stability-lab/src/bin/stability-runner.rs` | runner con evidencia JSON |
| `experiments/corex/stability-lab/tests/stability.rs` | tests de fuga nativos + corrida Miri + 3 demos |
| `docs/corex/evidence/stability-lab-report.json` | evidencia nativa |
| `docs/corex/evidence/stability-miri-report.json` | evidencia Miri (corrida + demos) |
