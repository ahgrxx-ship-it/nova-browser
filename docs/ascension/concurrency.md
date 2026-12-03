# M0021 · A4 — Concurrencia: coordinación sin segundo scheduler

Fecha: 2026-12-02 · rama `mission-021-024/project-ascension`

## 1. Estado verificado del código

| Mecanismo | Ubicación | Estado |
|-----------|-----------|--------|
| Scheduler único (single `Mutex` + cola de trabajo) | `policy/src/scheduler.rs` | ✓ propiedad de Codex; **no se crea ningún scheduler paralelo** |
| Canal acotado UI↔storage | `storage_ffi.rs`: `mpsc::sync_channel(128)` | ✓ backpressure: el producer no puede inundar al worker |
| Worker de storage con bucle de peticiones | `storage_ffi.rs` (`requests.recv()`) | ✓ un solo hilo, sin contención interna |
| Respuestas no bloqueantes en UI | `try_recv()` en el tick | ✓ la UI nunca bloquea esperando disco |
| Atómicas para contadores | descubiertas en CORE-X (6,1× vs mutex en contadores) | ✓ disponibles para contadores propios |
| Orden de locks | un lock por operación; el registry Liquid usa un único `Mutex` global | ✓ sin anidamiento → sin posibilidad de deadlock por orden |

## 2. Reglas de coordinación (no tocar sin acordar)

1. **Un scheduler.** Cualquier mejora de scheduling de CORE-X se aplica al
   scheduler existente (`policy/src/scheduler.rs`) o a los canales que lo
   alimentan. Prohibido un segundo scheduler (misión M0021 §4).
2. **Archivos con propietario.** `scheduler.rs`, `sessions.rs` → Codex;
   `native_shell.cpp` → Kilo; `cef_host.cpp`/CEF → Fortress. CORE-X propone
   cambios y los deja documentados aquí si el archivo está en manos de otro
   agente, o los aplica en rama propia y los deja probados.
3. **Canales acotados siempre.** Cualquier canal nuevo lleva capacidad
   explícita y política de descarte/backpressure documentada.
4. **Cancelación y coalescing** (resultados CORE-X aplicables): eventos de
   alta frecuencia (resize, scroll, invalidación) se coalescen antes de
   encolarse; las operaciones cancelables comprueban un token de cancelación
   antes de tocar estado compartido.

## 3. Hallazgos A3 asociados (aplicados en este bloque)

- `liquid/resources.rs`: los tres cachés (`BRUSH/GRADIENT/GEOMETRY`) solo
  exponen tamaño/limpieza; **no hay inserts en el camino actual** (la API
  `nort_liquid_resource_*` no se llama desde C++), por lo que no crecen.
  Quedan acotados por diseño en cuanto tengan consumidor.
- `liquid/state.rs`: registry con insert/destroy pareados pero **sin llamadas
  desde C++**; ahora con **límite defensivo `MAX_LIQUID_COMPONENTS = 4096`**
  (id `0` = fallo, sentinela ya reservada por `root_id = 0`).
