# CORE-X · Bloque H — Windows Systems Research (timers y QoS medidos)

Fecha: 2026-12-02 · Rama `mission-020/core-x-laboratory`
SO de la corrida: Windows 11 build 26200 (verificado con `RtlGetVersion`)

## Pregunta

Dos afirmaciones se repiten en la literatura de rendimiento de Windows y
NORT debería poder decidir sobre ellas con **mediciones propias**:

1. `Sleep(ms)` en Windows no respeta pedidos cortos; los waitable timers
   con `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` sí.
2. EcoQoS (power throttling) y bajar la prioridad del hilo "cuestan
   poco" cuando el sistema está tranquilo.

## Metodología

- **H1 · timers** (`src/timer.rs`): para cada intervalo de 1/2/5/10/15 ms
  se toman 30 muestras con tres métodos, en el mismo proceso:
  - `sleep` — `Sleep(ms)` tal cual, **sin** `timeBeginPeriod` (el
    comportamiento por defecto que vería un proceso que no toca el SO);
  - `timer-hires` — `CreateWaitableTimerExW` +
    `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`;
  - `timer-std` — el mismo timer sin el flag (aisla el efecto del flag).
  Se reporta mediana, p95, jitter (desv. estándar), **CV**, error
  (media − pedido) y % de muestras que se pasan de pedido + 1 ms.
- **H2 · QoS** (`src/qos.rs`): bucle de CPU calibrado (~250 ms por
  corrida) con cinco modos: `normal`, `eco-qos`
  (`SetThreadInformation(ThreadPowerThrottling,
  PROCESS_POWER_THROTTLING_EXECUTION_SPEED)`), `idle-priority`
  (−15), `below-normal` (−1) y `normal-restore`.
  - **Diseño intercalado**: cada ronda mide todos los modos; mediana por
    modo al final. El diseño secuencial arrastra la deriva de la sesión
    dentro del primer modo (observado en desarrollo: el `normal` inicial
    salió 4,9 % bajo por pagar el arranque).
  - **Control de deriva**: `normal` al inicio vs `normal-restore` al
    final; si se separan >5 % la corrida no se interpreta.
  - Un `QosGuard` (RAII) restaura prioridad y EcoQoS siempre, también en
    panic.
- 5 rondas por modo, CV por modo en la evidencia.

Evidencia: `docs/corex/evidence/windows-lab-report.json`
(`corex-windows-lab/1`, con so, capacidades del SO y CV por celda).

## Resultados H1 — precisión de timers

Mediana de 30 muestras por celda (ms):

| pedido | `sleep` | `timer-hires` | `timer-std` |
|-------:|--------:|--------------:|------------:|
| 1 ms | **15,6** | **1,5** | **15,6** |
| 2 ms | **15,6** | **2,1** | **15,7** |
| 5 ms | **15,8** | **5,1** | **15,5** |
| 10 ms | **15,4** | **10,2** | **15,6** |
| 15 ms | 15,6 (p95 29,7) | 15,2 | 15,5 (p95 26,5) |

`% de muestras que se pasan de pedido + 1 ms`: `sleep` y `timer-std` =
100 % (97–100 %) en todos los intervalos < 15 ms; `timer-hires` = **0 %**
en todos.

**Hallazgo 1 — `Sleep` tiene suelo en ~15,6 ms.** Pida 1 o 10 ms, la
mediana es siempre ~15,6 ms: el quantum/tick del sistema. Para pedidos de
1 ms el error medio es **+14,5 ms** y el 100 % de las corridas se pasa.
El p95 de 29,7 ms a intervalo 15 muestra que a veces espera **dos**
quantums.

**Hallazgo 2 — el flag de alta resolución es lo que importa, no el
timer.** `timer-std` (waitable timer sin flag) se comporta igual que
`Sleep` (~15,6 ms); con `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` la
latencia cae a ~pedido + 0,5 ms con **0 % de excesos** y jitter de
0,1–0,2 ms. El flag existe en este SO (creación verificada, reportado en
el JSON).

**Consecuencia para NORT**: cualquier retardo interno < 15 ms (animaciones
a paso fijo, polling de red, debounce) que use `Sleep` no está midiendo lo
que cree. Los waitable timers de alta resolución dan la precisión sin
`timeBeginPeriod` (que además afecta a todo el sistema).

## Resultados H2 — throughput con QoS

| modo | Mops | relativo | CV |
|------|-----:|---------:|---:|
| `normal` | 547,9 | 100,0 % | 1,3 % |
| `eco-qos` | 573,5 | **+4,7 %** | 1,0 % |
| `idle-priority` | 552,5 | +0,8 % | 0,6 % |
| `below-normal` | 552,2 | +0,8 % | 1,0 % |
| `normal-restore` | 557,6 | +1,8 % | 0,6 % |

Control de deriva: **+1,8 %** (dentro del ±5 % → la corrida es
interpretable). EcoQoS y el timer de alta resolución **soportados** en
este SO.

**Hallazgo 3 — en una máquina en calma, prioridad no cambia nada.**
`idle-priority` (−15) y `below-normal` dan +0,8 %, es decir **dentro de
la deriva de control (+1,8 %)**: sin contención que perder, la
prioridad del hilo no cuesta ni gana nada. Esto confirma la regla
práctica para NORT: el throttling de prioridad solo se nota bajo carga
compartida — **no medido aquí** (haría falta un sistema saturado).

**Hallazgo 4 — EcoQoS no redujo el throughput (+4,7 %, CV 1,0 %).**
Resultado contra-intuitivo y **pequeño**: el efecto (+4,7 %) solo un poco
por encima del control de deriva (+1,8 %), y en la dirección contraria a
la esperada (EcoQoS debería *bajar* la frecuencia, no subirla).

### Hipótesis NO medidas (marcadas como tales)

- *Por qué EcoQoS no frenó*: hipótesis — el planificador solo aplica el
  throttling cuando detecta que el hilo es sostenidamente "background" y
  un bucle de 250 ms es demasiado corto, o el hardware (frecuencias
  turbo) absorbe la orden. **No está medido**; confirmarlo requeriría
  leer contadores de frecuencia (ETW/PMC) durante la corrida.
- *Comportamiento bajo contención real*: no se creó carga externa (no
  afectar a otros procesos de la máquina es una restricción de la
  misión), así que el efecto de la prioridad en un sistema saturado
  queda **fuera de alcance** de este bloque.
- *Sesgo del diseño intercalado*: se cambió de secuencial a intercalado
  tras observar deriva; no se validó con una corrida que compare ambos
  diseños sobre la misma carga.

## Lecciones de método

1. **El control de deriva es obligatorio.** Sin `normal-restore` no se
   habría distinguido "+0,8 % de efecto real" de "+1,8 % de deriva de
   sesión".
2. **`eco_probe()` con `version: 0` devolvía `false` falso** — la API
   exige la versión actual también en la lectura; la primera corrida
   reportó "EcoQoS = no soportado" en un SO que sí lo soporta. Un probe
   mal calibrado inventa resultados negativos.
3. **El primer diseño (secuencial) tenía el arranque metido en la
   primera celda**; se detectó porque el `normal` inicial era el más
   bajo de todos. Cambiar el diseño, no "promediar más".

## Qué NO cubre

- Carga externa: todo se midió con la máquina en calma.
- Un solo SO (build 26200), un solo hardware, una corrida por hallazgo.
- No se midió `timeBeginPeriod` ni el efecto de EcoQoS en procesos
  multiproceso (CEF real).
- H1 no mide timers con `period` (recurrentes) ni APC timers.

## Artefactos

| Archivo | Qué es |
|---------|--------|
| `experiments/corex/windows-lab/src/timer.rs` | H1 (+7 tests) |
| `experiments/corex/windows-lab/src/qos.rs` | H2 (+5 tests) |
| `experiments/corex/windows-lab/src/stats.rs` | percentiles/CV (+4 tests) |
| `experiments/corex/windows-lab/src/report.rs` | evidencia (+4 tests) |
| `docs/corex/evidence/windows-lab-report.json` | JSON de la corrida |
