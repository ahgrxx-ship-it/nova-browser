# CORE-X · Auditoría de arquitectura (Bloque D)

**Fecha:** 2026-12-02 · **Repo:** rama `mission-020/core-x-laboratory` ·
**Método:** análisis de solo lectura del código fuente (sin ejecución), con
verificación posterior por grep de las afirmaciones críticas. Todo lo que
sigue es evidencia de código (`archivo:línea`); lo inferido está marcado
como **incertidumbre**. Este documento refleja el código real, no la
documentación de diseño (~30 markdowns de mayor alcance que `src/`).

---

## 1. Layout de paquetes

**No existe `[workspace]` de Cargo** (grep en los 4 `Cargo.toml` = 0 hits).
Cuatro paquetes independientes, cada uno con su lockfile:

| Paquete | Manifest | Tipo | Deps clave |
|---|---|---|---|
| `nort-browser` v0.2.0 | `Cargo.toml` | lib + bin implícito | `serde` (solo `NortConfig`) |
| `nort-spike-policy` v0.1.0 | `spikes/cef-shell/policy/Cargo.toml` | `staticlib`, sin bin | `rusqlite 0.37 (bundled)`, `serde`, path-dep a `nort-browser` |
| `corex-profiler` v0.1.0 | `tools/corex-profiler/Cargo.toml` | lib + bin | `windows-sys 0.101`, `serde`/`serde_json` |
| `corex-benchmark-lab` v0.1.0 | `tools/benchmark-lab/Cargo.toml` | lib + bin | `serde`/`serde_json` |

- `rust-toolchain.toml:1-5` — `channel 1.100.1`, `profile minimal`,
  `rustfmt`+`clippy`, target `x86_64-pc-windows-msvc`.
- Sin `[[bin]]` ni `[features]]` en ningún manifiesto (grep = 0).
- El lado C++ del navegador se construye con CMake
  (`spikes/cef-shell/CMakeLists.txt`, C++20, x64-MSVC, sandbox CEF
  obligatorio líneas 16-18) vía `build.ps1`, que fija
  `cef_binary_156.0.32+…chromium-156.0.8078.109` con SHA-256 verificado
  (`build.ps1:35-45`).
- CI: `rust.yml` (raíz + policy, sin tocar), `corex.yml` (aditivo, tools),
  `cef-prototype.yml` (policy tests → `build.ps1`/ctest → smoke → probes).

**Consecuencia operativa:** `cargo build` en la raíz nunca construye el
lado Rust del navegador; cada paquete se construye por `--manifest-path`
o por CMake.

## 2. Puntos de entrada

**Rust — 3 `fn main`:**

1. `src/main.rs:1-4` — scaffold: imprime *"NORT Browser foundation
   scaffold"* y *"This is not yet a browser: no engine or GUI is
   integrated."*
2. `tools/benchmark-lab/src/main.rs:154` — CLI `run|compare|list`.
3. `tools/corex-profiler/src/main.rs:158` — CLI `snapshot|watch`.

**C++/Windows (definidos en `spikes/cef-shell/`):**

4. **`NORT.exe`** — no se autora aquí: CMake copia el `bootstrap.exe` de
   CEF y lo renombra (`CMakeLists.txt:64-71`). Carga `NORT.dll`, que
   exporta `RunWinMain(HINSTANCE, LPWSTR, int, void*, cef_version_info_t*)`
   (`src/cef_host.cpp:1213`): rechaza sandbox nula (:1215), ejecuta
   `CefExecuteProcess` para roles subproceso (:1218-1219), prepara ACLs del
   sandbox (:1221), configura `CefSettings` (:1247-1259), `CefInitialize`
   (:1265), `CefRunMessageLoop` (:1273), `CefShutdown` (:1276).
   **Incertidumbre:** `CEF_BOOTSTRAP_EXPORT` no está definido en este repo;
   proviene de las cabeceras de CEF (derivado de `README.md:75-76`).
5. **`NORT-Connected.exe`** — `src/connected_main.cpp:5` `wWinMain`:
   marca `NORT_CONNECTED=1` y hace `CreateProcessW` de `NORT.exe` (:18).
6. **`nort-profile-cleaner.exe`** — `src/profile_cleaner_main.cpp:6`
   `wmain`: borrido diferido de perfiles temporales con handles heredados.
7. **4 binarios ctest** (`CMakeLists.txt:85-119`): `temporary_profile_test`,
   `tab_manager_test`, `credential_vault_test` (solo test — comentario
   `CMakeLists.txt:106`: *"Security prototype only; deliberately absent
   from the browser and page APIs"*), `package_members_test`.

## 3. Mapa de módulos `src/` (paquete raíz)

16 archivos, 636 líneas (`src/lib.rs:1-9` declara 6 módulos + constantes
de producto):

| Módulo | Líneas | Responsabilidad | Estado |
|---|---|---|---|
| `src/main.rs` | 4 | scaffold | stub |
| `src/config.rs` | 33 | `NortConfig`/`ResourceMode` serde (+ alias `NovaConfig`) | implementado, **sin consumidores** |
| `src/browser/engine.rs` | 7 | `trait BrowserEngine` — contrato vacío, sin impls ni llamadores | esqueleto |
| `src/browser/navigation.rs` | 44 | `NavigationTarget::parse` (rechaza control-chars, trim) | implementado + 4 tests |
| `src/browser/omnibox.rs` | 243 | enrutado offline URL/búsqueda: allow-list de esquemas, validación authority/IP/IPv6/puerto/IDN, loopback, percent-encoding de búsqueda, cap 16 KiB, rechazo bidi | **módulo más sustancial** + 3 tests |
| `src/browser/profile.rs` | 45 | `ProfileId` newtype (1-64 bytes, `[A-Za-z0-9_-]`) | implementado, sin consumidores |
| `src/diagnostics/mod.rs` | 2 | solo comentarios ("diagnostics live here") | **esqueleto vacío** |
| `src/resources/metrics.rs` | 32 | `MemorySnapshot{ws, private, gpu}` | implementado, sin consumidores |
| `src/resources/policy.rs` | 63 | `action_for_background_tab(pressure, tab)` puro | implementado, solo tests |
| `src/security/mod.rs` | 6 | doc + const `SECURITY_BASELINE` | **esqueleto doc-only** |
| `src/tabs/manager.rs` | 60 | `TabManager` Vec con rechazo de duplicados | implementado, solo tests |
| `src/tabs/state.rs` | 73 | `TabState` + `eligible_for_suspension()` | implementado, solo tests |

El navegador real está entero en `spikes/cef-shell/`
(21 `.cpp` + 12 headers ≈ 4.600 líneas C++; policy crate 10 archivos /
3.224 líneas; `tools/` 11 archivos Rust ≈ 2.570 líneas).

## 4. Hilos y concurrencia

**Rust — exactamente 2 sitios de spawn** (verificado por grep
`thread::(spawn|Builder)`):

- `spikes/cef-shell/policy/src/storage_ffi.rs:89` —
  `thread::Builder::new().name("nort-storage")`: **el único worker de
  persistencia**. Abre SQLite, drena un `Scheduler` acotado de 3
  prioridades (`scheduler.rs:20-94`, Mutex+Condvar), ejecuta 20
  `Operation`s, responde por `mpsc::sync_channel(128)` (:88) e invoca el
  callback C `notify` (:200); `Drop` cierra y hace join (:212-219).
- `spikes/cef-shell/policy/src/scheduler.rs:118` — `thread::spawn` **dentro
  de un test unitario**.

**Sin runtime async en ninguna parte** (grep `tokio|futures|async_std|
smol|rayon|crossbeam|async fn|block_on` = 0 en `*.rs`; ninguna de esas
deps en manifiestos).

**C++:**

- `src/feather_engine.cpp:32` — `std::thread thread_` ejecuta
  `FeatherEngine::Observe()`, bucle de muestreo de memoria/presión que
  llama a la policy Rust (`feather_engine.cpp:44-45,99,164`).
- Los hilos de CEF/Chromium los crea el runtime CEF, no el repo:
  evidencia de uso en `cef_host.cpp:1273` (`CefRunMessageLoop`),
  `trace_probe.cpp:57,95` (`CefPostDelayedTask(TID_UI,…)`).
- Temporizadores Win32 (no hilos): `native_shell.cpp:672` `SetTimer`
  150 ms (sugerencias del omnibox); `feather_engine.cpp:252-304`
  `SetTimer` 5000 ms.

**Tools:** profiler y benchmark-lab son monohilo (Ctrl+C del profiler vía
`SetConsoleCtrlHandler`, `platform.rs:320-333`).

## 5. Superficie FFI

El puente C↔Rust es **enteramente manual**: no hay cbindgen, bindgen ni
`build.rs` en todo el repo (greps = 0). CMake compila el staticlib
(`CMakeLists.txt:22-32`) y lo enlaza en `NORT.dll` (:56-58). Las
declaraciones C están **duplicadas a mano en 3 archivos C++**:
`cef_host.cpp:35-40`, `feather_engine.cpp:13-16`, `browser_data.cpp:11-19`.

**13 exports Rust `#[no_mangle] extern "C"`** (verificado por grep = 13):

| Archivo:línea | Función |
|---|---|
| `policy/src/lib.rs:20,70,86` | `nort_omnibox_resolve`, `nort_navigation_input_valid`, `nort_persistent_url_valid` |
| `policy/src/feather.rs:2,8,135,170,191,219` | `nort_feather_{restore_deferred, sample_seconds, can_warm, pressure, manual_block, observation_seconds}` |
| `policy/src/storage_ffi.rs:223,256,334,358` | `nort_storage_{start, request, poll, stop}` (handle opaco `*mut Worker`) |

**Dirección de llamadas:**

- **C++ → Rust:** llamadas directas por enlace estático (p. ej.
  `cef_host.cpp:127,187,408,625,849,1077`, `browser_data.cpp:44,49,58,71`).
- **Rust → C++:** solo vía punteros de función C pasados como argumento —
  `type Notify = extern "C" fn(usize)` / `type ReadReply = extern "C"
  fn(*mut c_void,*const u8,usize)` (`storage_ffi.rs:14-15`), invocados en
  `:200` y `:351`; en C++ se traducen a `PostMessageW` y `CefParseJSON`
  (`browser_data.cpp:22-31`), consumidos en el hilo UI
  (`native_shell.cpp:1023`).
- **Rust → Win32 directo:** `#[link] extern "system"` —
  `credentials.rs:147-171` (DPAPI `CryptProtectData/UnprotectData` +
  `LocalFree`), `downloads.rs:86-87,280-281,341-342`.

**Inventario `unsafe` (Rust): 55 líneas en 5 archivos; cero
`unsafe impl`.** Lint `#![deny(unsafe_op_in_unsafe_fn)]` en
`scheduler.rs:3` y `credentials.rs:6`.

| Archivo | Líneas | Qué hacen |
|---|---|---|
| `tools/corex-profiler/src/platform.rs` | **25** | FFI Win32 del profiler (Toolhelp/OpenProcess/GetProcessTimes/MemoryInfo/HandleCount/IoCounters/GuiResources/QueryFullProcessImageName/EnumWindows callback/SetConsoleCtrlHandler) — handle RAII con `CloseHandle` en `Drop` |
| `policy/src/lib.rs` | 12 | 3 `unsafe extern "C"` + `from_raw_parts`/`copy_nonoverlapping` con chequeos de null/solape/tamaño + `catch_unwind`; 7 en bloques test |
| `policy/src/storage_ffi.rs` | 10 | 4 `unsafe extern "C"` + `from_raw_parts`/`as_ref`/`Box::from_raw` sobre handle opaco |
| `policy/src/credentials.rs` | 4 | wipe de secretos (`write_volatile` :116, `Drop` :178), llamada DPAPI :213, lectura salida :245 |
| `policy/src/downloads.rs` | 4 | `GetDriveTypeW` :90, publicación atómica sin-reemplazo :290,361,369 |

Detalle del boundary FFI (chequeos en los exports): null, solape de
buffers, límite de capacidad, `catch_unwind` — ver `policy/src/lib.rs:21-68`.

## 6. Modelo de proceso e IPC

- **Multiproceso CEF, mismo ejecutable para todos los roles:**
  `CefExecuteProcess` en `cef_host.cpp:1218-1219`; en
  `OnBeforeCommandLineProcessing` (:1168-1184) se añaden
  `site-per-process` y `enable-features=NetworkServiceSandbox` solo en el
  proceso navegador; `command_line_args_disabled = true` (:1248) bloquea
  switches externos. Verificado por `tests/smoke.ps1:215-217` (exactamente
  un hijo `NORT.exe` con `--service-sandbox-type=network`) y :257-261 (cero
  huérfanos 5 s tras el apagado).
- **Sin código de pipes con nombre/sockets/RPC en el repo** (grep = 0).
  El transporte interproceso es el de CEF/Chromium — **implementación no
  está en este repo (incertidumbre; comportamiento CEF estándar)**.
- **Lanzamientos explícitos de subprocesos:** `connected_main.cpp:18`
  (`CreateProcessW` de NORT.exe), `profiles.cpp:558` (reinicio tras cambio
  de perfil), `temporary_profile.cpp:254-256` (limpiador con lista de
  handles heredados explícita, :243-244).
- **IPC in-proceso (proceso navegador):** worker Rust ↔ UI Win32 —
  `Scheduler` acotado para comandos, `sync_channel(128)` para respuestas,
  despertar con `PostMessageW(kReplyMessage)` (`browser_data.cpp:22-24`)
  manejado en `native_shell.cpp:1023`, respuesta síncrona vía
  `nort_storage_poll` (`browser_data.cpp:69-73`).

## 7. Persistencia y estado

- **Selección de raíz de perfil** — `profiles.cpp:564-623`: override de
  test `NORT_TEST_STORAGE_ROOT` (:568-571), si no
  `SHGetKnownFolderPath(FOLDERID_LocalAppData)` (:574) + `NORT Browser` /
  `NORT Connected` / variantes portables según env y marker `NORT.portable`
  (:578-580). Layout: `<root>\profiles.ini` (:585-617),
  `<root>\Profiles\<id>\browser.sqlite3`, `<root>\Profiles\<id>\Web`.
- **SQLite** — `policy/src/storage.rs:34-82`: flags
  `READ_WRITE|CREATE|NO_MUTEX`, `busy_timeout 250ms`, `PRAGMA
  trusted_schema=OFF; secure_delete=ON` (:48), transacción inmediata +
  `user_version`. Migraciones v1→v5 (bookmarks/visits STRICT, sessions,
  folder, downloads, feather); versiones >5 rechazadas (:66).
  Contenido: bookmarks/historial/sesiones (≤64 tabs)/registros de
  descarga/ajustes feather/import-export Netscape-HTML y Chrome-JSON con
  caps 4 MiB / 2000 items (`migration.rs:9-10`).
- **Estado CEF** — `cef_host.cpp:1247-1259`: `root_cache_path`/`cache_path`
  = `<profile>\Web`; `log_severity = LOGSEVERITY_DISABLE` (:1259).
- **Descargas** — directorio por defecto `FOLDERID_Downloads`
  (`download_manager.cpp:19`); Rust valida nombres, escribe en staging,
  marca zona Internet y publica atómico sin-reemplazo.
- **Secretos** — `policy/src/credentials.rs`: DPAPI con contexto
  `"NORT Rust synthetic credential v1\n<profile>\n<origin>"` (:194-197),
  wipe antes de liberar. **No cableado al producto** (solo en binario de
  test, `CMakeLists.txt:106-113`).
- **Instalador** — `distribution/NORT.iss:11,19`: `{localappdata}\Programs\
  NORT Browser`, `PrivilegesRequired=lowest`.
- `.gitignore` cubre el estado runtime (`*.sqlite3*`, `profiles/`,
  `user-data/`, `nort-trace-*`, `*.pftrace`).

## 8. Pruebas

| Conjunto | Cantidad | Ubicación |
|---|---|---|
| Unit Rust raíz `src/` | 24 | omnibox 3, navigation 4, profile 4, metrics 2, resources/policy 3, tabs 7, config 1 |
| Unit policy crate | 42 | storage 10, feather 7, migration 7, sessions 4, downloads 4, scheduler 3, FFI-lib 2, credentials 2, urls 2, storage_ffi 1 |
| Unit benchmark-lab | 28 | report 10, main 5, scenarios 5, stats 5, engine 3 |
| Unit corex-profiler | 25 | model 7, main 5, tree 5, watch 5, export 3 |
| Integración Win32 (vivas) | 4 | `tools/corex-profiler/tests/live.rs` (`cfg(windows)`) |
| **Total Rust** | **123** | |

- **C++ ctest:** 4 ejecutables (`CMakeLists.txt:85-119`, timeouts 15 s):
  temporary_profile (~17 checks), tab_manager (~16), credential_vault (14),
  package_members (allowlist de ficheros de programa).
- **Python:** 9 sondas/benchmarks en `spikes/cef-shell/tests/`
  (`benchmark_tree.py` 263 líneas con servidor fixture local, restore,
  downloads, lifecycle, cpu_tree, codec, profile, upgrade).
- **PowerShell:** 5 (`smoke.ps1` 300+ líneas con aserciones de
  subprocesos y apagado limpio, onboarding, downloads, distribution ×2).
- **CI:** `rust.yml` (raíz + policy), `corex.yml` (tools: fmt/check/test/
  clippy en windows-latest), `cef-prototype.yml` (policy → ctest → smoke ×4
  modos → probes → packaging).

## 9. Hallazgos factuales (solo observaciones)

1. **Esqueletos vacíos en `src/`:** `diagnostics/mod.rs` (2 líneas de
   comentarios), `security/mod.rs` (doc + una const), `browser/engine.rs`
   (trait sin impl ni llamadores — grep `BrowserEngine` solo su definición
   y 2 menciones en markdown).
2. **El paquete raíz no es un navegador:** `src/main.rs:3` lo declara; el
   navegador real es `spikes/cef-shell/` (nombrado "spike" en
   `README.md:1` y `CEF-SPIKE-PLAN.md`).
3. **Código raíz sin consumidores no-test:** `NortConfig`/`NovaConfig`,
   `TabManager`, `MemorySnapshot`, `action_for_background_tab`,
   `ProfileId` (raíz), `PRODUCT_TAGLINE`, `SECURITY_BASELINE`.
4. **`ProfileId` duplicado e inconexo:** `src/browser/profile.rs:2` (sin
   usar) vs `spikes/cef-shell/policy/src/credentials.rs:17` (usa el
   vault DPAPI).
5. **Declaraciones FFI duplicadas a mano en 3 archivos C++** sin
   cbindgen/bindgen/build.rs: el desfase de firmas solo se detecta al
   enlazar o en tests.
6. **`unwrap()/expect()` casi todo en código de test.** Ocurrencias no-test:
   `policy/src/migration.rs:60,64` (protegidas por validación previa, pero
   implícita), `policy/src/scheduler.rs:88` (invariante), 7 en
   `tools/corex-profiler/tests/live.rs`. Recuentos test-heavy:
   `storage.rs` 88, `downloads.rs` 38, `migration.rs` 30.
7. **`panic!` en producción = 0** en Rust; 2 `unreachable!` en
   benchmark-lab (`main.rs:175`, `report.rs:223`) con tests que los cubren.
8. **`TODO|FIXME|XXX|HACK` = 0** en `*.rs` y en `spikes/cef-shell/`.
9. **Sin workspace Cargo:** 4 manifiestos/4 lockfiles; `tools/` y el
   policy solo se construyen por `--manifest-path` o CMake.
10. **CI con estado externo hard-codeado:** `cef-prototype.yml` reutiliza
    artefactos clavados al commit `6dbd5554…`, run `45911994555` e ids de
    artefactual `15154823257`/`45897818168`; además los nombres dicen
    `NORT-0.20.0-preview.5` mientras `Cargo.toml` es `0.2.0` (drift de
    versión).
11. **Código muerto por diseño:** `credential_vault.cpp` y su test solo
    se enlazan al binario de test (`CMakeLists.txt:106-113`), nunca a
    `nort-spike` (:46-48).
12. **Drift documental:** ~30 markdowns describen una arquitectura mucho
    mayor que la que contiene `src/`; este documento refleja código.
13. **Falsos positivos descartados durante la auditoría** (verificados):
    el supuesto mojibake de `.github/workflows/corex.yml` es un em-dash
    UTF-8 válido (`E2 80 94`), y `"espaA?ol"` en `omnibox.rs` es `ñ`
    U+00F1 correcta — artefactos de consola, no corrupción.

## 10. Incertidumbres marcadas

- Origen de `CEF_BOOTSTRAP_EXPORT` (cabeceras CEF, no verificado en repo).
- Implementación del transporte IPC entre procesos CEF (fuera del repo).
- Comportamiento exacto de `CefExecuteProcess` en roles subproceso (CEF
  estándar, no auditado aquí).

## 11. Derivación a bloques posteriores

- **Bloque F (FFI):** 13 exports + 55 líneas `unsafe` + declaraciones
  manuales duplicadas → candidatas a pruebas de tamaño/alineación y
  conmutación a generación automática.
- **Bloque E (Memory/Concurrency Lab):** 2 únicos hilos Rust con patrón
  worker+canal acotado; candidatos a litmus de carrera/fuga aislados.
- **Bloque J (Security):** DPAPI (prototype-only), publicación de
  descargas sin-reemplazo, `trusted_schema=OFF`, allowlist de paquete, y
  el drift de `cef-prototype.yml` (ids externos hard-codeados).
