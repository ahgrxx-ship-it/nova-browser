# CORE-X · Bloque G — Compiler Optimization Lab (LTO / CGU / PGO medido)

Fecha: 2026-12-02 · Rama `mission-020/core-x-laboratory`

## Pregunta

¿Qué gana NORT al activar LTO, reducir codegen units o aplicar PGO, y a
qué coste de compilación? Antes de tocar el perfil de release del navegador,
la respuesta se mide en un binario aislado que ejercita el código real.

## Metodología

- **Workload**: `corex-workload` — 500 000 entradas × 3 rutas reales de
  `nort-browser` (omnibox, `NavigationTarget::parse`, política de pestañas),
  con PRNG xorshift64* de semilla fija. No añade dependencias.
- **6 configuraciones**, todas `--release` y `--locked`, cada una con su
  propio `--target-dir` (todo build es limpio por construcción):

  | config | flags |
  |--------|-------|
  | `baseline` | defaults de Cargo (LTO off, CGU 16) |
  | `lto-thin` | `CARGO_PROFILE_RELEASE_LTO=thin` |
  | `lto-fat` | `CARGO_PROFILE_RELEASE_LTO=fat` |
  | `cgu1` | `CARGO_PROFILE_RELEASE_CODEGEN_UNITS=1` |
  | `thin-cgu1` | ambos |
  | `pgo` | `-Cprofile-generate` → workload → `-Cprofile-use` (dos builds) |

- **9 corridas por config** con warmup descartado; se reporta mediana y CV.
- **Control de corrección**: el checksum del workload debe ser idéntico en
  las 6 configuraciones. Si alguna difiere, el experimento es inválido.
  (Resultado: **6/6 idénticos**.)

Evidencia: `docs/corex/evidence/compiler-lab-report.json`
(`corex-compiler-lab/1`, con los 9 tiempos crudos por config).

## Resultados (entries=500 000, runs=9)

| config | build (ms) | tamaño | mediana (ms) | CV | Δtamaño | Δruntime |
|--------|-----------:|-------:|-------------:|---:|--------:|---------:|
| `baseline` | 6 628 | 166.5 KiB | 328.0 | 2.1 % | — | — |
| `lto-thin` | 7 633 | 165.0 KiB | 311.0 | 2.5 % | −0,9 % | **−5,2 %** |
| `lto-fat` | 8 401 | 159.5 KiB | 313.0 | 1,4 % | **−4,2 %** | −4,6 % |
| `cgu1` | 6 504 | 166.5 KiB | 346.0 | 1,0 % | 0,0 % | **+5,5 %** |
| `thin-cgu1` | 7 505 | 165.0 KiB | **301.0** | 1,7 % | −0,9 % | **−8,2 %** |
| `pgo` | 13 798 | 166.5 KiB | 352.0 | 1,3 % | 0,0 % | **+7,3 %** |

Tamaño del binario exacto: 170 496 B (baseline) vs 163 328 B (`lto-fat`).

## Hallazgos

**1. `thin-cgu1` gana en runtime: −8,2 %** (328 → 301 ms). Es el mejor de
los seis y **la única combinación donde los dos flags se potencian**:
`lto-thin` solo da −5,2 %, `cgu1` solo da **+5,5 %** (empeora), y juntos
dan −8,2 %. El efecto no es aditivo, es de interacción.

**2. `lto-fat` gana en tamaño: −4,2 %** (170 496 → 163 328 B) con −4,6 % de
runtime, a cambio de **+26 % de tiempo de build** (6,6 → 8,4 s).

**3. `cgu1` por sí solo empeora el runtime (+5,5 %).** Medido con CV del
1,0 %, así que está por encima del ruido. Contra-intuitivo pero consistente
con que un solo codegen unit serializa el backend de LLVM sin que haya LTO
que aproveche el cross-module inlining.

**4. PGO empeora el runtime (+7,3 %) y duplica el build (13,8 s).** El
perfil **sí se generó de verdad**: 6 archivos `.profraw` en el directorio
de datos, el mayor de 2,08 MB, recogidos de la primera pasada del workload.
No es un falso negativo por perfil vacío.

### Hipótesis NO medidas (marcadas como tales)

- *Por qué PGO empeora*: el workload es un bucle sintético de ~330 ms; el
  perfil puede capturar un patrón que no generaliza, o la recompilación con
  `-Cprofile-use` puede degradar el inlining respecto al build limpio.
  **No está medido** — requeriría separar layout del código de la calidad
  del branch profiling (p. ej. con `perf`/ETW sobre el binario real).
- *Por qué `cgu1` solo empeora*: misma falta de medición; sería necesario
  inspeccionar el ensamblado o el tiempo por módulo para confirmar la
  hipótesis de serialización.
- *Si el orden se mantiene en el navegador completo*: aquí solo se midió un
  binario de 166 KiB sin CEF, sin UI y sin SQLite en el hot path. El orden
  de las configuraciones puede cambiar en `NORT.exe`.

## Significancia (por qué ahora sí se puede afirmar)

La primera corrida de desarrollo usó 50 000 entradas: medianas de 36–41 ms
con CV del 1,9–5,0 %, es decir **las diferencias estaban dentro del ruido**
y no se podía afirmar nada sobre runtime. Se repitió con 500 000 entradas
(10× trabajo, builds limpios otra vez): CV bajó al 1,0–2,5 % y las
diferencias de 18–27 ms quedaron por encima del ruido. El tamaño del binario
es determinista y no depende de esto.

Lección de método: **un benchmark más corto que su propio ruido no mide
nada**; el CV tiene que reportarse junto al resultado, no omitirse.

## Coste de build (para decidir en el CI real)

| decisión | Δruntime | Δtamaño | Δbuild |
|----------|---------:|--------:|-------:|
| `thin-cgu1` | −8,2 % | −0,9 % | +13 % |
| `lto-fat` | −4,6 % | −4,2 % | +26 % |
| `pgo` | +7,3 % | 0,0 % | +108 % |

Recomendación para el perfil de release de NORT: **`thin-cgu1`** como
punto de partida (mejor runtime, coste de build modesto), dejando `lto-fat`
si el tamaño del binario pesa más que el tiempo de arranque. **No activar
PGO** hasta medirlo sobre el binario completo.

## Qué NO cubre

- Un solo workload (sintético, CPU-bound, sin I/O ni CEF).
- Una sola sesión de medición, un solo procesador, sin control térmico.
- No se midió `opt-level=3` vs `s`, ni `panic=abort`, ni `strip`.
- No se midió el tiempo de arranque real de `NORT.exe` (requiere CEF).

## Artefactos

| Archivo | Qué es |
|---------|--------|
| `experiments/corex/compiler-lab/src/main.rs` | workload determinista (+4 tests) |
| `experiments/corex/compiler-lab/src/bin/runner.rs` | orquestador y estadísticas (+6 tests) |
| `docs/corex/evidence/compiler-lab-report.json` | evidencia con los tiempos crudos |
