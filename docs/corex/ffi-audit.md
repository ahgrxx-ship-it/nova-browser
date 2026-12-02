# CORE-X · Bloque F — Auditoría FFI Rust ↔ C++ (MSVC x64)

Fecha: 2026-12-02 · Rama `mission-020/core-x-laboratory`

## Qué se audita

La frontera `spikes/cef-shell/policy` (Rust, `staticlib`) ↔
`spikes/cef-shell/src` (C++, CEF). Es la única frontera binaria real del
navegador: `NORT.exe` une ambos lados en un mismo proceso, sin serde, sin
JSON y sin margen para equivocarse en los tipos.

## Metodología (tres capas, ninguna sustituye a la anterior)

1. **Comparación estática de firmas** — las 13 declaraciones `extern "C"`
   del C++ contra los 13 `#[no_mangle]` del Rust, una por una.
2. **`static_assert` en tiempo de compilación** (`probe.cc`) — tamaño de
   cada tipo, tamaño de cada puntero a función, `noexcept` en las 13, y el
   recuento del enum `Operation`. Si algo se mueve de un lado, el build de
   la sonda falla; no el runtime de NORT.
3. **Enlace y ejecución reales** — `cl.exe /std:c++20 /MT` enlaza contra el
   mismo `.lib` que el `CMakeLists.txt` del spike usa para `NORT.exe`, y las
   44 comprobaciones se ejecutan contra el binario enlazado.

Reproducción:

```powershell
# 1. El staticlib, con la MISMA CRT que el build real del spike
$env:RUSTFLAGS = '-C target-feature=+crt-static'
cargo +1.100.1-x86_64-pc-windows-msvc build --release --locked `
  --target x86_64-pc-windows-msvc --manifest-path spikes/cef-shell/policy/Cargo.toml

# 2. Compilar, enlazar y ejecutar la sonda
experiments\corex\ffi-audit\build-probe.bat
experiments\corex\ffi-audit\probe.exe "$env:TEMP\"
```

## Hallazgo 1 — el CRT del build estáticamente enlazado (informativo)

`spikes/cef-shell/CMakeLists.txt:27` compila el policy con
`RUSTFLAGS=-C target-feature=+crt-static`. Un `cargo build` normal **no**
usa esa flag, así que el `.lib` por defecto queda con CRT dinámica y no
enlazaría limpio contra el C++ `/MT` del spike (o peor: enlazaría con dos
CRT distintas en un mismo proceso). La sonda reproduce la flag real.

**Acción:** el comando de reproducción de arriba es el canónico. No usar el
`.lib` de un build sin `+crt-static`.

## Hallazgo 2 — las 13 firmas coinciden

| # | Función | C++ | Rust | Tamaño args | Retorno |
|---|---------|-----|------|-------------|---------|
| 1 | `nort_navigation_input_valid` | `cef_host.cpp` | `lib.rs:71` | `ptr + size_t` | `bool` (1 B) |
| 2 | `nort_omnibox_resolve` | `cef_host.cpp` | `lib.rs:21` | `ptr + size_t + bool + ptr + size_t` | `size_t` (8 B) |
| 3 | `nort_persistent_url_valid` | `cef_host.cpp` | `lib.rs:87` | `ptr + size_t` | `bool` (1 B) |
| 4 | `nort_feather_manual_block` | `cef_host.cpp` | `feather.rs:192` | `u32 + u64` | `u32` (4 B) |
| 5 | `nort_feather_restore_deferred` | `cef_host.cpp` | `feather.rs:3` | `size_t ×3` | `bool` (1 B) |
| 6 | `nort_feather_sample_seconds` | `feather_engine.cpp` | `feather.rs:9` | `u32 + u64 + u64 + bool` | `u32` (4 B) |
| 7 | `nort_feather_can_warm` | `feather_engine.cpp` | `feather.rs:135` | `u32 + u64 + u64` | `bool` (1 B) |
| 8 | `nort_feather_pressure` | `feather_engine.cpp` | `feather.rs:171` | `u32 + u64 + u64` | `u32` (4 B) |
| 9 | `nort_feather_observation_seconds` | `feather_engine.cpp` | `feather.rs:220` | `u32 + u64 + u64 + bool + bool + u32` | `u32` (4 B) |
| 10 | `nort_storage_start` | `browser_data.cpp:12` | `storage_ffi.rs:223` | `u16* + size_t + fn* + uintptr_t` | `Worker*` (8 B) |
| 11 | `nort_storage_request` | `browser_data.cpp:14` | `storage_ffi.rs:256` | `ptr + u32 + u32 + i64 + ptr + size_t + ptr + size_t` | `bool` (1 B) |
| 12 | `nort_storage_poll` | `browser_data.cpp:17` | `storage_ffi.rs:334` | `ptr + fn* + ptr` | `bool` (1 B) |
| 13 | `nort_storage_stop` | `browser_data.cpp:18` | `storage_ffi.rs:358` | `ptr` | `void` |

Recuento cruzado: **13 `#[no_mangle]` en el policy, 13 declaraciones en el
C++**. No hay export Rust sin consumidor ni declaración C++ sin
implementación (este último caso además lo cubriría `LNK2019` en el build
real).

`Operation`: 20 variantes en ambos lados (`Check = 1` … `Suggest = 20`),
verificado por `static_assert` y por `Operation::parse(20)` de Rust.

Todas las 13 son `noexcept` — Rust marca `extern "C"` como `nounwind`, así
que un pánico no puede escapar hacia el C++ (que sería UB con MSVC). Queda
escrito en `static_assert`: si eso cambiara, el build de la sonda falla.

## Hallazgo 3 — 44 comprobaciones funcionales en verde

Evidencia: `docs/corex/evidence/ffi-audit-report.json`
(`corex-ffi-audit/1` → `checks: 44, failures: 0, verdict: OK`).

| Área | Casos | Qué cubre |
|------|-------|-----------|
| Omnibox | 8 | host explícito → URL directa; palabras → búsqueda con `%20`; rechazo de vacío y de `javascript:`; punteros nulos; capacidad 0 no escribe |
| Navegación | 3 | acepta URL, rechaza blanco y caracteres de control |
| URLs | 5 | https e IPv6 con puerto aceptados; espacio interior, otro scheme y userinfo rechazados |
| Feather | 15 | `sample_seconds` (memoria/panel/baja), `can_warm` (máquina grande/pequeña), `pressure` (histeresis 2/1/0/3), `observation_seconds` (panel/crítica/constrained/juego/delegación), `manual_block` (consentimiento/reciente/sin consentimiento), `restore_deferred` |
| Storage | 8 | arrancar worker real con path UTF-16 absoluto; `Visit` válido aceptado; no-persistable rechazado; operación desconocida, `serial=0` y `key=0` rechazados; `poll` sin colgar; `stop` sin crash |

El worker de storage es el único caso que toca estado real: crea el
directorio temporal, arranca el hilo, encola, lee y para. Los demás son
funciones puras.

## Los 9 fallos de la primera ejecución (y por qué no eran bugs del Rust)

La primera corrida dio `checks: 44, failures: 9`. Los nueve eran
**expectativas mal leídas por el auditor**, no defectos del código
auditado — y es exactamente el tipo de error que esta sonda está diseñada
para forzar a corregir:

| Fallo reportado | Qué decía el código de verdad |
|---|---|
| omnibox: google search | `example.com` tiene punto → `authority_kind` lo devuelve como host explícito → `https://example.com`, no una búsqueda |
| omnibox: rejects inner space | un espacio **no** rechaza: cae al provider con `%20` |
| omnibox: google search (2.º caso) | igual que arriba, expectativa corregida |
| feather: pressure 9% | `available < 256 MiB` también fuerza `2`; `available=9` cumplía ese umbral |
| feather: panel 5s | `observation_seconds` no tiene "headroom": `panel ‖ pressure==2 → 5`, `pressure==1 → 10`, `game → 60`, si no delega |
| feather: keeps base | idéntico: delega en `sample_seconds`, no conserva un valor base |
| feather: manual block ×2 | `manual_block(0, 4)` → `9` (idle < 30 s) y `(4, 0)` → `3` (bit de veto), no "keeps/advances round" |
| storage: accepts a persistable url | **`serial == 0 \|\| key <= 0` rechaza** (línea 289): la llamada usaba `key=0` |

Lección de proceso: las firmas se pueden comparar "a ojo", pero el
comportamiento no. Cada fallo obligó a leer la función real y, en cuatro
casos, a descubrir una regla que la inspección superficial no mostraba
(histeresis de `pressure`, umbral de 256 MiB, `key <= 0`).

## Qué NO cubre esta auditoría

- **No prueba UB en vivo**: no hay `miri` ni sanitizer en el camino FFI
  (sería un experimento aparte, Bloque K). Los `static_assert` cubren
  tamaño/alineación/convenión, no la validez de los punteros.
- **No prueba concurrencia real**: el worker se llama desde un solo hilo.
  El uso concurrente real (CEF llamando desde varios hilos) está cubierto
  parcialmente por los tests del propio policy, no aquí.
- **No prueba lifetime de punteros**: si el C++ liberara algo que Rust
  retiene entre llamadas, esta sonda no lo vería. Es un riesgo de diseño,
  no de ABI.
- **Un solo compilador**: MSVC x64. No hay clang-cl ni GNU en la matriz.

## Artefactos

| Archivo | Qué es |
|---------|--------|
| `experiments/corex/ffi-audit/probe.cc` | la sonda (38 `static_assert` + 44 comprobaciones) |
| `experiments/corex/ffi-audit/build-probe.bat` | compila y enlaza con vcvars64 + CRT estática |
| `experiments/corex/ffi-audit/probe.exe` | binario (no se commitea) |
| `docs/corex/evidence/ffi-audit-report.json` | evidencia viva de la corrida |
