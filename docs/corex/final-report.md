# CORE-X · Bloque K — Informe de rendimiento final (Misión 020)

Fecha: 2026-12-02 · Rama `mission-020/core-x-laboratory` → PR #18
contra `mission-014/project-beta`.

## Resumen ejecutivo

El laboratorio CORE-X construyó **6 herramientas** y **7 experimentos**
sobre el código real de NORT, con **~250 pruebas en verde** y 13
archivos de evidencia. Las conclusiones que cambian decisiones:

1. **Release: `thin` LTO + `codegen-units = 1` → −8,2 % de runtime**
   medido (328→301 ms, CV 1,7 %, 6 configuraciones con checksum
   idéntico). **PGO empeora +7,3 %** con perfil real verificado → no
   activar hasta medir sobre el binario completo con CEF.
2. **`Sleep` tiene suelo en ~15,6 ms** en Windows; para esperas <15 ms
   la única vía medida es el waitable timer con
   `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` (latencia = pedido + ~0,5 ms,
   0 % de excesos).
3. **Cero fugas y cero degradación sobre código real**: 254 000 allocs
   vuelven exactamente al baseline (delta 0 B), 15 s de carga intensiva
   sin crecimiento (handles +0…+3, degradación 0,0 % en 30 ventanas),
   Miri limpio con sus **3 detectores verificados que sí disparan**.
4. **Seguridad: 1 vulnerabilidad real encontrada y corregida**
   (RUSTSEC-2026-0459 / CVE-2026-119375, SQLite bundled) + 0 en el
   resto de superficies revisadas.
5. **La medición encontró 8 bugs de instrumentación** a lo largo de la
   misión (tabla §Lecciones) — todos corregidos con evidencia
   antes/después. Ningún hallazgo de rendimiento se afirmó sin superar
   el ruido de su propia medición.

## Superficie auditada

| área | bloque | artefacto | resultado |
|------|--------|-----------|-----------|
| andamiaje + profiler | B | `tools/corex-profiler/` (29 tests) | 201 procesos en 13–17 ms; watch auto-coste 0,52 % |
| benchmarks reproducibles | C | `tools/benchmark-lab/` (28 tests) | 7 escenarios; compare consciente del ruido |
| arquitectura | D | `docs/corex/architecture-audit.md` | mapa proceso/hilos/FFI; 4 paquetes sin workspace; 3 esqueletos vacíos |
| memoria | E1 | `experiments/corex/memory-lab/` (18 tests) | 4 experimentos CONFIRMADO |
| concurrencia | E2 | `experiments/corex/concurrency-lab/` (26 tests) | 5/5 litmus verdes ×5 corridas |
| FFI | F | `experiments/corex/ffi-audit/` | 44/44 checks, 13 firmas cruzadas |
| compilador | G | `experiments/corex/compiler-lab/` (10 tests) | 6/6 configs, checksums idénticos |
| Windows | H | `experiments/corex/windows-lab/` (20 tests) | H1 concluyente, H2 no concluyente declarado |
| estrés + estabilidad | I | `tools/stress-engine/` (21) + `experiments/corex/stability-lab/` (8+Miri) | 4/4 PASS; delta 0 B; Miri limpio 3/3 demos |
| seguridad | J | `docs/corex/security-audit.md` | 1 CVE corregido; 10/10 lockfiles limpios |

## Hallazgos de rendimiento (con evidencia)

### 1. Compiler Lab — cómo compilar NORT

6 configuraciones sobre el mismo workload (500 k entradas, checksum
idéntico obligatorio), builds limpios, mediana de 9 corridas:

| configuración | runtime | tamaño | build |
|---------------|--------:|-------:|------:|
| baseline (release) | 328 ms | 170 496 B | 5,3 s |
| **`thin-cgu1`** | **301 ms (−8,2 %)** | 166 848 B | 7,8 s |
| `lto-fat` | 313 ms (−4,6 %) | **163 328 B (−4,2 %)** | 6,6 s |
| `cgu1` solo | **346 ms (+5,5 %)** | 167 680 B | 5,5 s |
| `lto-thin` solo | 311 ms (−5,2 %) | 166 880 B | 7,5 s |
| `pgo` | **351 ms (+7,3 %)** | 165 904 B | 13,8 s |

- **Recomendación**: perfil de release `thin` + `codegen-units = 1`.
- **No activar PGO** hasta medirlo sobre `NORT.exe` completo (el
  perfil real sí se verificó: 6 `.profraw`, el mayor 2,08 MB).
- Primera corrida (50 k entradas) cayó *dentro del ruido* (CV
  1,9–5,0 %) → se repitió con 10× trabajo hasta CV 1,0–2,5 %. **Un
  benchmark más corto que su ruido no mide nada.**

### 2. Memory Lab — patrones de asignación

| experimento | antes | después | delta |
|-------------|------:|--------:|------:|
| `vec-grow` vs `reserve` (1 M elems) | 19 allocs / 8,00 MiB / 4,48 ms | **1 alloc / 7,63 MiB / 2,11 ms** | −78 % allocs, −53 % tiempo |
| strings por fila vs arena (10 k filas) | 20 001 allocs / 0,38 MiB | **1 alloc / 0,15 MiB** | −99,99 % allocs |
| retención tras free cíclico | — | ratio 1,004 (≈1,0) | sin retención |
| leak registry | — | 1 detectada con `mem::forget`, 0 falsos positivos | — |

**Recomendación**: `Vec::with_capacity` en todo buffer que crece;
arena/`String` acumulador para el parseo de filas de página.

### 3. Concurrency Lab — qué sincronización usar

| escenario | resultado |
|-----------|-----------|
| contador: mutex vs atómica (6 hilos × 1 M) | mutex 272,5 ms vs **atómica 44,7 ms = 6,10×** (totales exactos) |
| canal acotado vs sin acotar (50 k × 4 KiB) | pico en vuelo **8** vs **90** (12,7 vs 15,5 ms) |
| check-then-act sin lock | perdió **500/1000** (determinista) vs 0 con `fetch_add` |
| orden de locks opuesto vs mismo | opuesto **2/2 deadlock** vs mismo **2/2 éxito** (0,15 ms) |
| detector de ciclos estilo lockdep | 3/3 ciclos rechazados, 0 falsos positivos |

**Recomendación**: atómicas para contadores compartidos, canales
acotados para backpressure, y nunca check-then-act sin cerradura.

### 4. Stress Engine — degradación bajo carga (código real)

15 s × 4 escenarios × 4 hilos, monitor Win32 cada 500 ms:

| escenario | throughput | handles | degradación (30 ventanas) | veredicto |
|-----------|-----------:|--------:|--------------------------:|-----------|
| `omnibox-flood` | 9,96 M resolves/s | +3 | 0,0 % | **Pass** |
| `tabs-policy` | 68,3 M ops/s | +0 | 0,0 % | **Pass** |
| `alloc-churn` | 330 k lotes/s | +0 | 0,0 % | **Pass** |
| `thread-churn` | 12,66 k spawns/s | +1 | 0,0 % | **Pass** |

Working set plano (pendiente ≤ 6,2 KiB/s). Sin creep en 15 s; la
detección precisa de fugas la hace el Stability Lab (delta exacto 0).

### 5. Stability Lab — fugas y UB

- **Nativo** (allocator contador): 30 000 ciclos → 254 000 allocs =
  254 000 deallocs, `live_bytes` **1 197 → 1 197 (delta 0 B)**; 0
  violaciones de protección de pestañas en 31 665 decisiones.
- **Miri** (nightly): corrida limpia exit 0 **y 3/3 demos
  intencionados detectados** (carrera, OOB, fuga → exit 1 con mensaje
  exacto). Sin los demos, "0 fallos" no probaría nada.

### 6. Windows Systems Research — timers y QoS

- **H1 (concluyente)**: `Sleep` suelo ~15,6 ms (error +14,5 ms a 1 ms,
  100 % excesos, p95 29,7 ms). `timer-std` idéntico → **el flag
  `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` es lo que importa**: latencia
  = pedido + ~0,5 ms, 0 % excesos, jitter 0,1–0,2 ms.
- **H2**: prioridad −15/−1 → +0,8 % (dentro de la deriva de control
  +1,8 %): sin efecto en máquina en calma. EcoQoS +4,7 % (CV 1,0 %)
  **contra-intuitivo y NO concluyente** — 3 hipótesis sin medir
  (umbral del planificador, absorción por turbo, frecuencia).

**Recomendación**: esperas sub-15 ms solo con waitable timer hires;
no derivar decisiones de QoS del resultado EcoQoS actual.

### 7. Seguridad (Bloque J)

- **RUSTSEC-2026-0459 / CVE-2026-119375 corregido**: `rusqlite`
  0.37→0.41.1 / `libsqlite3-sys` 0.35→0.39.1 (SQLite bundled
  ≥ 3.54.0). 1 línea de adaptación; 42/42 tests.
- 10/10 lockfiles: 0 vulnerabilidades, 0 warnings. Job CI
  `security-audit` (`--deny warnings`) en cada push.
- Revisión manual: `unsafe` real en `src/` = 0; SQL parametrizado;
  traversal protegido con tests; 0 secretos; 0 flags inseguros;
  sin cripto propia (DPAPI).

## Recomendaciones accionables para NORT

1. **Perfil de release**: `lto = "thin"`, `codegen-units = 1`
   (−8,2 % medido). No PGO aún.
2. **Timers**: `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` para esperas
   < 15 ms; `Sleep` solo para ≥ 15 ms.
3. **Memoria**: `with_capacity` predecido + arena para parseo de filas
   (medido: −78 % y −99,99 % de allocs).
4. **Concurrencia**: atómicas para contadores, canales acotados,
   prohibido check-then-act sin lock.
5. **Seguridad**: mantener el gate `cargo-audit` del CI; el fix de
   SQLite ya está aplicado en `spikes/cef-shell/policy`.
6. **Preservar el invariante de pestañas**: ninguna pestaña con datos
   sin guardar sale elegida para suspender (testado: 0 violaciones en
   31 665 decisiones).

## Hipótesis NO medidas (declaradas como tales)

- Por qué PGO empeora (+7,3 %): layout vs branch profiling, sin
  perfilar.
- Por qué `cgu1` aislado empeora (+5,5 %) pero potencia `thin`.
- Mecanismo del +4,7 % de EcoQoS (3 hipótesis abiertas).
- Si el orden `thin-cgu1 > lto-fat > baseline` se mantiene en
  `NORT.exe` con CEF completo.
- Fugas a horas (la ventana medida es 15 s + 30 000 ciclos); Miri no
  cubre la FFI con CEF.
- Contención real de prioridad/EcoQoS (la máquina estaba en calma).

## Lecciones de método (bugs de instrumentación encontrados)

| # | bug | evidencia |
|---|-----|-----------|
| 1 | parser CLI no consumía valores de flags | Bloque B, test |
| 2 | raíces huérfanas desordenaban el árbol del profiler | Bloque B |
| 3 | suma vacía imprimía `-0.0 %` | Bloque B |
| 4 | contadores globales contaminados por `cargo test` paralelo | Bloque E1 (ratio 1,54 → lock) |
| 5 | deadlock del propio litmus "mismo orden" + flakiness de `try_lock` | Bloque E2 (barrera de liberación, ×5 corridas) |
| 6 | 9 fallos de FFI = expectativas del auditor, no del código | Bloque F (tabla de lecciones) |
| 7 | `eco_probe()` con `version: 0` → "no soportado" falso; diseño secuencial metía arranque en la 1.ª celda | Bloque H (rediseño intercalado) |
| 8 | test de worker con `stop=false` colgó la corrida 900 s; mediana de mitad par tomaba el elemento superior | Bloque I (dos tests, mediana real) |

Reglas derivadas: (a) todo umbral de veredicto se prueba con datos
sintéticos; (b) todo detector se demuestra que dispara; (c) un
benchmark se descarta si su CV supera el delta; (d) los tests de
control prueban ambas direcciones.

## Índice de evidencia

| archivo | schema |
|---------|--------|
| `evidence/corex-profiler-{snapshot,watch}.{json,csv}` | `corex-profiler/1` |
| `evidence/benchmark-lab-run{1,2}.{json,csv}` + compare | `corex-benchmark-lab/1` |
| `evidence/memory-lab-report.json` | `corex-memory-lab/1` |
| `evidence/concurrency-lab-report.json` | `corex-concurrency-lab/1` |
| `evidence/ffi-audit-report.json` | `corex-ffi-audit/1` |
| `evidence/compiler-lab-report.json` | `corex-compiler-lab/1` |
| `evidence/windows-lab-report.json` | `corex-windows-lab/1` |
| `evidence/stress-engine-report.json` | `corex-stress-engine/1` |
| `evidence/stability-lab-report.json` | `corex-stability-lab/1` |
| `evidence/stability-miri-report.json` | `corex-stability-miri/1` |
| `evidence/security-audit-report.json` | `corex-security-audit/1` |

Informes por bloque: `architecture-audit.md` (D), `ffi-audit.md` (F),
`compiler-lab.md` (G), `windows-lab.md` (H), `stress-engine.md` (I-1),
`stability-lab.md` (I-2), `security-audit.md` (J). Estado completo en
`CORE-X-STATUS.md`.

## Herramientas que quedan para el proyecto

- `tools/corex-profiler` — snapshots/watch de procesos (JSON/CSV).
- `tools/benchmark-lab` — micro-benchmarks con réplicas y compare.
- `tools/stress-engine` — 4 escenarios de carga con veredicto.
- `experiments/corex/*` — memory, concurrency, compiler, windows,
  stability labs reproducibles.
- CI: `corex.yml` (8 tools + `security-audit`), aditivo a `rust.yml`.
