# CORE-X-STATUS — Misión 020 · Project CORE-X

Laboratorio de ingeniería de sistemas avanzada y rendimiento de NORT.
Rama: `mission-020/core-x-laboratory` (base: `mission-014/project-beta`).
Directorio independiente: `%USERPROFILE%\Desktop\NORT-CoreX`.
Propietario: OpenCode. No se modifican las carpetas de Kilo (`NORT-OpenCode`) ni Codex (`nova-browser`).

## Entorno verificado (1 dic 2026)

- `gh` autenticado como `ahgrxx-ship-it` (scope `repo`, `workflow`).
- Remoto: `https://github.com/ahgrxx-ship-it/nova-browser.git`.
- Rust: toolchain fijada `1.100.1` (rust-toolchain.toml); GNU activa por defecto en el host,
  toolchain `1.100.1-x86_64-pc-windows-msvc` instalada. `cargo`/`rustup` en `~\.cargo\bin`
  (no en el PATH de sesión; se añade por sesión, sin tocar la instalación global).
- `cargo` 1.100.1 / `rustc` 1.100.1 operativos dentro del repo.
- Los paquetes raíz (`nort-browser`) son Rust puro con `serde`; el puente C++ vive en
  `spikes/cef-shell/`. CI base (`rust.yml`) ejecuta fmt/check/test en raíz.
- `src/diagnostics/` está vacío (solo esqueleto). No hay profiler propio todavía.

## Estructura de entrega (directorios propios)

- `tools/corex-profiler/` — NORT CoreX Profiler (CLI independiente).
- `tools/benchmark-lab/` — Benchmark Lab reproducible.
- `tools/stress-engine/` — Stress Engine.
- `experiments/corex/` — prototipos y experimentos de optimización.
- `docs/corex/` — auditoría, informes y evidencia.
- `.github/workflows/corex.yml` — CI propio (aditivo; no se toca `rust.yml`).

## Reglas operativas

1. Commits y push tras cada bloque funcional. Sin fusiones automáticas.
2. Nada de datos personales, perfiles reales ni credenciales en artefactos.
3. Hipótesis sin medición se marcan como hipótesis; evidencia antes/después.
4. No ejecutar benchmarks intensivos simultáneamente con Kilo/Codex (coordinar por este archivo).
5. No desactivar sandbox, Site Isolation, TLS ni flags de seguridad en ningún experimento.
6. Pruebas: `cargo fmt --check`, `cargo check --locked`, `cargo test --locked`
   (raíz) y los checks equivalentes de cada crate en `tools/`.

## Bloques de trabajo

| # | Bloque | Estado |
|---|--------|--------|
| A | Andamiaje, registro de estado, checkpoint inicial | hecho |
| B | CoreX Profiler v1 (snapshot, árbol, muestreo, JSON/CSV) | hecho |
| C | Benchmark Lab (escenarios, réplicas, mediana/dispersión) | hecho |
| D | Auditoría de arquitectura (mapa proceso/hilos/FFI/módulos) | hecho |
| E | Rust Memory Lab y Concurrency Lab (prototipos aislados) | hecho |
| F | Auditoría FFI Rust↔C++ con pruebas de tamaño/alineación | hecho |
| G | Compiler Optimization Lab (LTO/CGU/PGO medido) | hecho |
| H | Windows Systems Research (EcoQoS, throttling, waitable timers) | hecho |
| I | Stress Engine + Stability Lab (Miri, fugas, carreras) | hecho |
| J | Security Audit de dependencias/`unsafe`/rutas | hecho |
| K | Informe de rendimiento final + PR a `mission-014/project-beta` | hecho |

## Registro de progreso

- **2026-12-01 · Bloque A** — Clone independiente en `NORT-CoreX`, rama
  `mission-020/core-x-laboratory` creada desde `origin/mission-014/project-beta`
  (0ebb6f9). Entorno de compilación verificado (Rust 1.100.1, MSVC presente).
  Registro creado. Checkpoint inicial subido.
- **2026-12-01 · Bloque B** — `tools/corex-profiler/` CLI completo
  (`snapshot` | `watch`, filtros `--pid/--name`, `--tree`, `--json`, `--csv`,
  `--interval-ms` ≥50, `--duration-sec` ≥1, `--top`, `--no-windows`).
  Colección Win32 con handles RAII (Toolhelp32 + OpenProcess con fallback de
  derechos), identidad `(pid, creation_time)` anti-reutilización de PID,
  CPU% normalizado a capacidad total, I/O en bytes/s, redacción de rutas de
  usuario, CSV incremental con flush por muestra, JSON `corex-profiler/1`.
  29 pruebas (20 unit + 5 CLI + 4 live Win32) en verde; `cargo fmt --check`,
  `cargo check --locked` y `cargo test --locked` de raíz en verde.
  Evidencia viva: `docs/corex/evidence/corex-profiler-{snapshot,watch}.{json,csv}`
  — snapshot 201 procesos en 13–17 ms; watch 10 muestras/5 s, auto-coste
  medio 0.52% de capacidad.
  Correcciones encontradas con las pruebas (evidencia antes/después):
  (1) parser CLI no consumía valores de flags; (2) raíces huérfanas no se
  marcaban y el árbol no se ordenaba en raíces; (3) suma flotante vacía
  imprimía `-0.0%`; (4) métricas ilegibles mostraban `0` fabricado → ahora
  `None`/`-` en todas partes.
- **2026-12-01 · Bloque C** — `tools/benchmark-lab/` motor de
  micro-benchmarks reproducibles: calibración automática de iteraciones,
  warmup, réplicas (la réplica es la unidad de análisis), estadísticas
  (mediana, p95, min/max, media, desviación típica, CV%, MAD) y salida
  JSON (`corex-benchmark-lab/1`) + CSV. 7 escenarios deterministas
  (alloc, memcpy, hash, JSON, sort, UTF-8, parse-float) sin I/O ni red.
  Comparador `compare` con veredictos conscientes del ruido (delta debe
  superar `max(2%, CV de ambas corridas)`) y **detección de sesgo
  sistemático**: si casi todos los escenarios se mueven en la misma
  dirección, avisa que es efecto de máquina, no cambios reales.
  28 pruebas en verde; fmt/check/test --locked de raíz verdes.
  Hallazgo medido (evidencia en `docs/corex/evidence/`): dos corridas
  idénticas consecutivas del mismo binario dieron −4% a −11% en los
  7 escenarios (mediana −6.5%) — primera corrida fría (cachés, análisis
  de Defender, rampa de CPU). Lección operativa para la misión: calentar
  la máquina e intercalar A/B/A/B antes de creer cualquier delta.
- **2026-12-02 · Bloque D** — Auditoría de arquitectura en
  `docs/corex/architecture-audit.md` (solo lectura + verificación por
  grep). Resultados clave: 4 paquetes Cargo **sin workspace** (raíz,
  policy staticlib, 2 tools); el navegador real es
  `spikes/cef-shell/` (CMake + CEF 156, ~4.600 líneas C++) y `src/` son
  636 líneas con 3 esqueletos vacíos (`diagnostics`, `security`,
  `browser/engine`); **2** sitios de spawn de hilos en todo Rust (worker
  `nort-storage` + 1 test), sin runtime async; FFI manual de **13**
  exports `extern "C"` declarados a mano en 3 archivos C++ (sin
  cbindgen/build.rs), **55** líneas `unsafe` en 5 archivos, cero
  `unsafe impl`/`panic!` en producción, 0 TODO/FIXME; 123 tests Rust + 4
  ctest + 9 sondas Python + 5 PS. Falsos positivos de consola
  descartados con bytes verificados (UTF-8 correcto). Hallazgos con
  evidencia para bloques F/E/J en la §11 del informe.
- **2026-12-02 · Bloque E (1/2) — Memory Lab** —
  `experiments/corex/memory-lab/`: `#[global_allocator]` con contadores
  atómicos (allocs/bytes pedidos/live/pico/fallos), registry de fugas
  `Tracked<T>` (workflow prototype, no heap profiler — documentado) y 4
  experimentos **medidos**, no supuestos. Evidencia en
  `docs/corex/evidence/memory-lab-report.json` (`corex-memory-lab/1`):
  (1) `vec-grow-vs-reserve` 1M elems → grow **19 allocs / 8.00 MiB /
  4.48 ms** vs reserve **1 alloc / 7.63 MiB / 2.11 ms** (CONFIRMADO);
  (2) `strings-per-row-vs-arena` 10k filas → per-row **20.001 allocs /
  0.38 MiB** vs arena **1 alloc / 0.15 MiB** (CONFIRMADO); (3)
  `leak-registry-demo` → 1 detectada tras `mem::forget`, 0 falsos
  positivos con drop normal; (4) `free-pattern-retention` 2048×4 KiB
  free de cada 2 → ratio **1.004** (≈1.0 esperado). 18 pruebas en verde
  (11 unit + 2 CLI + 5 integración con el allocator real); clippy
  `-D warnings` y fmt limpios; raíz fmt/check/test --locked verdes.
  **Bug de medición encontrado y corregido con evidencia**: los
  contadores son globales y `cargo test` corre en paralelo — un test
  contamina la ventana de otro (reserve mostró 12 allocs, ratio 1.54);
  ahora los tests que miden toman `MEASURE_LOCK` (documentado en el
  propio test). Nota: los contadores incluyen ruido del harness; cada
  experimento lo declara en `notes`.
- **2026-12-02 · Bloque E (2/2) — Concurrency Lab** —
  `experiments/corex/concurrency-lab/`: 5 experimentos, todos **safe
  Rust** (los "carreras"/"deadlocks" son patrones demostrados, no UB).
  Evidencia en `docs/corex/evidence/concurrency-lab-report.json`
  (`corex-concurrency-lab/1`), 5/5 veredictos en verde:
  (1) `counter-mutex-vs-atomic` 6 hilos × 1M → mutex **272.5 ms** vs
  atómica **44.7 ms** = **6.10×** (ambos totales exactos 6.000.000);
  (2) `channel-bounded-vs-unbounded` 50k×4 KiB → acotado pico **8** en
  vuelo vs sin acotado **90** (muestreado `sent−received` tras cada
  envío), 12.7 vs 15.5 ms; (3) `lost-update-check-then-act` 500 rondas →
  perdió **500 de 1000** incrementos con fetch_add control en **1000**
  (determinista por Barrier); (4) `deadlock-opposite-lock-order` →
  orden opuesto **2/2 bloqueados** (302 ms ≥ timeout 300) vs mismo orden
  **2/2 éxito** en 0.15 ms; (5) `lock-order-cycle-detector` estilo
  lockdep → 3/3 aceptadas en orden consistente, **3/3 ciclos rechazados**
  (par, bucle A→B→C→A, auto-arista) con **0 falsos positivos**.
  26 pruebas (17 unit + 3 CLI + 6 integración) en verde ×5 corridas
  consecutivas; clippy `-D warnings`, fmt, check/test --locked verdes.
  **Dos bugs de harness encontrados y corregidos con evidencia**:
  (a) el control "mismo orden" hacía rendezvous *después* de tomar el
  candado A → ambos hilos deadlockaban en A + la barrera (el propio
  test se colgaba); ahora el caso igual espera antes de bloquear y el
  opuesto después, documentado en `litmus.rs` y techo de reloj en el
  test. (b) flakiness real: el primer hilo en expirar su deadline
  soltaba su candado y el `try_lock` del otro hilo devolvía éxito
  (un hilo reportaba éxito, otro timeout) → **barrera de liberación**
  añadida: ninguno suelta su primer candado hasta que ambos terminaron
  de competir. Verificado ×5 corridas seguidas.
- **2026-12-02 · Bloque F — Auditoría FFI Rust↔C++** —
  `experiments/corex/ffi-audit/`: sonda `probe.cc` (38 `static_assert` +
  44 comprobaciones) enlazada con `cl.exe` contra el mismo `.lib` que usa
  el `CMakeLists.txt` de `spikes/cef-shell` para `NORT.exe`. Informe en
  `docs/corex/ffi-audit.md`, evidencia
  `docs/corex/evidence/ffi-audit-report.json` (`corex-ffi-audit/1` →
  `checks: 44, failures: 0, verdict: OK`). Resultados: **(1)** las **13
  firmas coinciden** entre `extern "C"` (C++) y `#[no_mangle]` (Rust),
  recuento cruzado 13 = 13 sin exports huérfanos; `Operation` = 20
  variantes en ambos lados; las 13 son `noexcept` (Rust `extern "C"` =
  `nounwind`, así que un pánico no puede escapar hacia MSVC). **(2)**
  Hallazgo de build: el spike compila el policy con
  `RUSTFLAGS=-C target-feature=+crt-static` (`CMakeLists.txt:27`); un
  `cargo build` normal produce CRT dinámica y no es el `.lib` correcto →
  el comando de reproducción del informe es el canónico. **(3)** La
  primera corrida dio **9 fallos, todos errores de expectativa del
  auditor** (no bugs del Rust), documentados como tabla de lecciones:
  `example.com` es host explícito (no búsqueda), un espacio en el omnibox
  no rechaza sino que codifica `%20`, `pressure` tiene umbral de 256 MiB
  además del de porcentaje, `observation_seconds` delega en
  `sample_seconds` (no conserva un valor base), `manual_block` devuelve
  `9` si idle < 30 s, y `storage_request` exige `serial != 0 && key > 0`.
  Lección: las firmas se comparan a ojo, el comportamiento no.
  **Límites declarados** (no cubiertos): UB en vivo (sería miri/sanitizer,
  Bloque K), concurrencia real de CEF, lifetime de punteros entre llamadas,
  y un solo compilador (MSVC x64). Gates raíz verdes: fmt, check --locked,
  test --locked (24), clippy -D warnings.
- **2026-12-02 · Bloque G — Compiler Optimization Lab** —
  `experiments/corex/compiler-lab/`: workload determinista (500 000
  entradas × omnibox + `NavigationTarget::parse` + política de pestañas,
  xorshift64* semilla fija) + runner que compila 6 configuraciones en
  `--release` con `--target-dir` aislado (builds limpios) y mide tamaño,
  build y mediana de 9 corridas con CV. Evidencia
  `docs/corex/evidence/compiler-lab-report.json` (`corex-compiler-lab/1`);
  informe `docs/corex/compiler-lab.md`. **6/6 checksums idénticos**
  (ninguna configuración cambió el comportamiento). Resultados:
  **`thin-cgu1` gana runtime −8,2 %** (328→301 ms, CV 1,7 %) y es la
  única combinación donde los flags se potencian (thin solo −5,2 %,
  `cgu1` solo **+5,5 %**); **`lto-fat` gana tamaño −4,2 %**
  (170 496→163 328 B) con −4,6 % runtime a cambio de +26 % de build;
  **PGO empeora +7,3 %** y duplica el build (13,8 s) — con perfil real
  verificado (6 `.profraw`, el mayor 2,08 MB, no es perfil vacío).
  Hipótesis NO medidas y marcadas como tales: por qué PGO empeora
  (layout vs branch profiling), por qué `cgu1` solo empeora, y si el
  orden se mantiene en `NORT.exe` con CEF. **Método**: la primera corrida
  (50 000 entradas) dio CV 1,9–5,0 % sobre medianas de 36–41 ms → las
  diferencias estaban *dentro del ruido* y no se podía afirmar nada; se
  repitió con 10× trabajo y builds limpios hasta que el CV bajó a
  1,0–2,5 %. Lección: un benchmark más corto que su propio ruido no mide
  nada. 10 pruebas (4 workload + 6 runner); fmt, clippy -D warnings y
  check/test --locked verdes. Recomendación para el release de NORT:
  `thin-cgu1`, no activar PGO hasta medirlo sobre el binario completo.
- **2026-12-02 · Bloque H — Windows Systems Research** —
  `experiments/corex/windows-lab/`: H1 timers (Sleep vs waitable timer
  con/sin `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`, 1/2/5/10/15 ms × 30
  muestras) y H2 QoS (EcoQoS, `THREAD_PRIORITY_IDLE/BELOW_NORMAL` con
  **rondas intercaladas** + control de deriva). Evidencia
  `docs/corex/evidence/windows-lab-report.json` (`corex-windows-lab/1`);
  informe `docs/corex/windows-lab.md`. SO: Win11 build 26200, EcoQoS y
  timer hires soportados. **H1 (concluyente)**: `Sleep` tiene suelo en
  **~15,6 ms** para cualquier pedido <15 ms (error +14,5 ms a 1 ms, 100 %
  de excesos, p95 29,7 ms = doble quantum); `timer-std` se comporta igual
  → **el flag de alta resolución es lo que importa, no el timer**: con
  él, latencia = pedido + ~0,5 ms, **0 % de excesos**, jitter 0,1–0,2 ms.
  **H2**: deriva de control +1,8 % (sin deriva); prioridad −15/−1 da
  +0,8 % → **dentro de la deriva, sin efecto medible en máquina en
  calma** (confirmado: la prioridad solo cuenta bajo contención, no
  medido aquí); EcoQoS **+4,7 % (CV 1,0 %)** — contra-intuitivo y solo
  un poco por encima del control, marcado como **no concluyente** con 3
  hipótesis NO medidas (umbral de tiempo del planificador, absorción por
  turbo, frecuencia no leída). **Bugs de medición encontrados con
  evidencia**: (a) `eco_probe()` leía con `version: 0` y devolvía "no
  soportado" falso en un SO que sí lo soporta; (b) el diseño secuencial
  metía el arranque del proceso en la primera celda (`normal` inicial
  4,9 % bajo) → rediseño a intercalado; (c) CV por celda añadido para
  poder distinguir señal de ruido. 20 pruebas en verde; fmt, clippy
  `-D warnings`, check/test `--locked` verdes. Nota de entorno:
  `rust-toolchain.toml` fija GNU en el host → los crates `windows-sys`
  requieren `cargo +1.100.1-x86_64-pc-windows-msvc` explícito.
- **2026-12-02 · Bloque I — Stress Engine + Stability Lab** —
  **I-1 `tools/stress-engine/`**: 4 escenarios sobre código real
  (omnibox-flood, tabs-policy, alloc-churn, thread-churn), 15 s × 4
  hilos, monitor Win32 cada 500 ms (working set, privados, handles),
  ventanas de throughput y veredicto con umbrales testeados
  (`analysis.rs`, 9 tests con datos sintéticos). Evidencia
  `docs/corex/evidence/stress-engine-report.json`
  (`corex-stress-engine/1`); informe `docs/corex/stress-engine.md`.
  **4/4 PASS, sin degradación (0,0 % en 30 ventanas) ni fugas**:
  omnibox **9,96 M resolves/s** (WS +0,1 MiB, handles +3), tabs-policy
  68,3 M ops/s (handles +0), alloc-churn 330 k lotes/s (WS estable,
  crecimiento esperado no flaggeado), thread-churn **12,66 k
  spawns+joins/s** con trabajo real dentro (≈3,1 k por hilo/s).
  Pendiente de WS ≤6,2 KiB/s en todos. **I-2
  `experiments/corex/stability-lab/`**: allocator contador
  (`#[global_allocator]`, desactivado bajo Miri) + ciclos reales.
  Runner: **30 000 ciclos, 254 000 allocs = 254 000 deallocs, delta
  exacto 0 B** (1 197 → 1 197), 0 violaciones de protección de
  pestañas sobre 31 665 decisiones — evidencia
  `stability-lab-report.json`, informe `docs/corex/stability-lab.md`.
  **Miri** (nightly 1.102.0 + miri, instalado para la misión): corrida
  limpia **exit 0** (sin UB/carreras/fugas en los ciclos reales) y
  **3/3 demos intencionados detectados** (carrera de datos, OOB/dangling,
  fuga — exit 1 con el mensaje exacto cada uno; uno por uno porque Miri
  aborta en la primera detección) — evidencia
  `stability-miri-report.json`. Sin los demos, "0 fallos" no probaría
  nada. **Bug de test encontrado (colgó la corrida 900 s)**: el primer
  test de `worker` creaba `stop=false` con comentario "ya estaba en
  true" → bucle infinito; dividido en dos tests (progreso-hasta-parar +
  ya-parado-no-hace-nada). Otro: la "mediana" de mitad par tomaba el
  elemento superior y el test sintético de degradación lo cazó.
  21 (stress) + 8 (stability, nativos; +1 limpio y 3 demos bajo Miri)
  pruebas en verde; fmt, clippy
  `-D warnings`, check/test `--locked` verdes en ambos + raíz.
  CI: `corex-stress-engine` y `corex-stability-lab` añadidos a la
  matriz de `corex.yml` (6 tools ahora). Límites declarados: 15 s por
  escenario (no horas), Miri no cubre FFI con CEF ni tests con sleeps
  (Concurrency Lab), una corrida de Miri por comando.
- **2026-12-02 · Bloque J — Security Audit** — Máquina + revisión
  manual. `cargo audit` 0.23.0 (DB RustSec 2026-12-01, 1 594
  advisories) sobre **los 10 lockfiles** (27 crates externos únicos;
  deps de runtime raíz: solo `serde` — sin HTTP/TLS/async/cripto
  propios). **Hallazgo real: RUSTSEC-2026-0459 / CVE-2026-119375** en
  `libsqlite3-sys 0.35.0` (SQLite bundled < 3.54.0): una BD + WAL
  hermano con page-size distinto puede devolver **bytes no
  inicializados de caché del proceso** (vector local, perfil
  plantado/sincronizado). **Fix aplicado**: `rusqlite 0.37 → 0.41.1` /
  `libsqlite3-sys 0.35 → 0.39.1` en `spikes/cef-shell/policy` +
  1 línea de código (`PAGE_SIZE as i64 + 1`: rusqlite 0.41 quitó
  `ToSql for usize`). Verificado: policy check/test/fmt/clippy verdes
  (**42/42 tests**) y re-auditoría **0 vulns, 0 warnings en 10/10**.
  Revisión manual (todas con evidencia en
  `docs/corex/evidence/security-audit-report.json`, informe
  `docs/corex/security-audit.md`): `unsafe` real en `src/` = **0**
  (112 líneas en tools/experiments/spikes, todas con `SAFETY` o en
  tests); FFI `storage_ffi.rs` valida null/alineación/longitud/path
  absoluto + `catch_unwind` en cada entrada; SQL 100 % parametrizado
  (`suggest()` acota 512 chars, rechaza control-chars, `instr()` sin
  comodines, LIMIT 256/512); traversal protegido en `downloads.rs`
  (`unsafe_name`, `safe_dir` con drive checks, tests); memcpy C++
  acotado (`>=4095` guard); **0 secretos** (patrones de entropía), **0
  flags inseguros en código** (solo en docs como prohibición), sin
  cripto propia (DPAPI). Higiene de evidencia: rutas de usuario
  re-redactadas (`%USERPROFILE%`). CI: job **`security-audit`** nuevo
  en `corex.yml` (todos los lockfiles con `--deny warnings` en cada
  push) + rutas `spikes/cef-shell/policy/**` y `Cargo.lock` en los
  triggers. Límites: cargo-audit no ve C++ de CEF ni DLLs del
  sistema; se tomó la línea mínima parcheada 0.41.x (0.43 existe).
- **2026-12-02 · Bloque K — Informe de rendimiento final + PR** —
  `docs/corex/final-report.md`: resumen ejecutivo con las 5
  conclusiones que cambian decisiones (release `thin-cgu1` −8,2 % /
  no PGO; `Sleep` suelo 15,6 ms → timer hires; 0 fugas y 0
  degradación sobre código real; 1 CVE corregido; 8 bugs de
  instrumentación cazados), superficie auditada por bloque, 6 secciones
  de hallazgos con tablas antes/después, 6 recomendaciones accionables
  para NORT, hipótesis NO medidas declaradas, lecciones de método y
  índice de las 11 evidencias. `docs/corex/README.md` reindexado (los
  archivos planificados AUDIT.md/PERFORMANCE-REPORT.md/… no existen:
  se sustituyen por los informes reales). **PR #18** verificada: base
  `mission-014/project-beta`, head `mission-020/core-x-laboratory`,
  12 commits recibidos al verificar (A→J; el commit de este bloque
  completa 13), draft → lista para revisión. Misión
  CORE-X completa: A–K "hecho", 6 herramientas + 7 experimentos,
  ~250 pruebas en verde, gates raíz (fmt/check/test/clippy) verdes.
