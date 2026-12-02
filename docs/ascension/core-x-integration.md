# M0021 · A1 — Clasificación de resultados CORE-X

Fecha: 2026-12-02 · Rama `mission-021-024/project-ascension`
Fuente: `docs/corex/final-report.md` + evidencia `docs/corex/evidence/`.

Regla: nada se incorpora solo porque funcionó en un microbenchmark.
Cada resultado lleva su condición de verificación sobre NORT.exe.

## 1. Aplicables inmediatamente (bajo riesgo, ya verificados en CORE-X)

| resultado | evidencia CORE-X | acción en Ascension |
|-----------|------------------|---------------------|
| `rusqlite 0.41.1` / `libsqlite3-sys 0.39.1` (CVE-2026-119375) | audit 10/10 limpio, 42/42 tests | ya integrado (M0021 §5 re-verifica) |
| Gate `cargo audit --deny warnings` en CI | job `security-audit` en `corex.yml` | ya integrado |
| Redacción de rutas de usuario en evidencia | `redact_path()` con tests | política mantenida en toda la evidencia |
| `Vec::with_capacity` en buffers de crecimiento conocido | −78 % allocs, −53 % tiempo (1 M elems) | aplicar en rutas calientes de NORT (§3) |
| Arena para parseo de filas | −99,99 % allocs (10 k filas) | aplicar donde NORT construya filas por registro |
| Contadores compartidos → atómicas | 6,10× vs mutex (6 hilos × 1 M) | aplicar en contadores del policy/shell |
| Canales acotados con backpressure | pico 8 vs 90 en vuelo | verificar que el scheduler de Codex ya lo usa (§4) |
| Umbral de veredicto con tests sintéticos | `analysis.rs` 9 tests | patrón reutilizado en nuevas herramientas |
| Demo de detectores (`#[ignore]` que deben fallar) | Miri 3/3 | patrón reutilizado |

## 2. Aplicables después de medir (requieren NORT.exe completo)

| resultado | por qué hay que medir | cómo se verificará |
|-----------|----------------------|--------------------|
| `thin` LTO + `codegen-units=1` (−8,2 % en workload Rust) | el policy es solo parte de NORT.exe; el grueso es C++/CEF | A2: build baseline vs optimizado → tamaño, arranque, benchmarks |
| Flags C++ `/GL`+`/LTCG` (equivalente C++ de thin LTO) | no medidos en CORE-X (solo Rust) | A2: mismo protocolo A/B |
| Patrones de memoria en rutas reales (paginación storage, `browser_data`) | microbenchmark ≠ código real | A3: profiler/contador antes-después en uso real |
| Waitable timer hires para esperas < 15 ms | H1 es de Windows puro; NORT puede no tener esas esperas | B11: inventariar timers de NORT y medir |
| Prioridades/EcoQoS | H2 **no concluyente** (+4,7 % con CV 1,0 %) | B11/C12: solo con cargas representativas |
| Orden `thin-cgu1 > lto-fat > baseline` en el binario completo | hipótesis abierta declarada en CORE-X | A2: repetir matriz reducida sobre NORT.exe |

## 3. No recomendados (evidencia negativa o prohibido)

| resultado | evidencia | decisión |
|-----------|-----------|----------|
| **PGO** | +7,3 % runtime con perfil real verificado (6 `.profraw`) | **no activar** hasta medir sobre NORT.exe completo con justificación |
| `codegen-units=1` **sin** LTO | +5,5 % (empeora solo) | solo en combinación `thin+cgu1` |
| EcoQoS aplicado | +4,7 % contra-intuitivo, no concluyente | no aplicarDecisiones basadas en él |
| Vaciado artificial de working set | prohibido por la misión | no usar |
| Sustituir `Sleep` por timers hires indiscriminadamente | H1: `Sleep` está bien para ≥ 15 ms | sustituir solo donde la precisión sea necesaria |
| Reducir resolución/FPS/calidad en multimedia | prohibido por la misión | no usar |

## 4. Pendientes de investigación

- Por qué PGO empeora (layout vs branch profiling) — sin perfilar.
- Comportamiento de prioridad/EcoQoS bajo contención real (CORE-X midió en calma).
- Fugas a plazos largos (ventanas medidas: 15 s y 30 000 ciclos).
- Si el orden de configuraciones se mantiene con CEF completo (hipótesis).
- `lto-fat` como opción de tamaño (−4,2 %, +26 % build) si el tamaño
  distribuido importa — candidato a medir en A2, no asumir.

## 5. Coordinación con otros agentes

- **Scheduler (Codex)**: `mission-014` ya trae scheduler con prioridades
  justas y reply backlog acotado (`policy/src/scheduler.rs`) — A4
  verifica que no duplicamos eso; no crear un segundo scheduler.
- **Multimedia/graphics (Codex)**: C16 comprueba, no reescribe.
- **UI Liquid (Kilo)**: M0024 repara su `native_shell.cpp`, conservando
  la dirección visual; no rediseño incompatible.
