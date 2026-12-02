# CORE-X · Bloque J — Security Audit (dependencias, unsafe, rutas)

Fecha: 2026-12-02 · Rama `mission-020/core-x-laboratory`
Evidencia: `docs/corex/evidence/security-audit-report.json`

## Pregunta

¿Hay vulnerabilidades publicadas, `unsafe` injustificado, secretos o
superficies de inyección/traversal en el árbol de NORT? La auditoría
tiene dos partes: **máquina** (cargo-audit sobre los 10 lockfiles) y
**revisión manual** de las clases clásicas sobre el código real.

## Superficie

- **10 lockfiles**, **27 crates externos únicos**. Deps de runtime del
  crate raíz: **solo `serde`** — sin cliente HTTP, sin stack TLS, sin
  runtime async, sin librería criptográfica propia (la red es de
  CEF/Chromium; las credenciales usan **DPAPI** vía
  `CryptProtectData`, no cripto casera).
- `unsafe` real en `src/` raíz: **0** (los 2 hits de grep son nombres
  de tests). Las 112 líneas del repo están en tools/experiments/spikes,
  cada una con comentario `SAFETY` o en código de test/demo.

## Hallazgo 1 — vulnerabilidad real detectada y corregida

`cargo audit` (DB RustSec 2026-12-01, 1 594 advisories) encontró en el
único lockfile con superficie real:

> **RUSTSEC-2026-0459 / CVE-2026-119375** — `libsqlite3-sys 0.35.0`
> (SQLite bundled < 3.54.0): al abrir una BD junto a un WAL hermano con
> page-size distinto, las queries pueden devolver **bytes no
> inicializados de la caché de páginas del proceso**. Vector local:
> otra parte escribe un par BD+WAL manipulado; la víctima lo abre.

Exposición en NORT: `spikes/cef-shell/policy` abre
`browser.sqlite3` del directorio de perfil — un perfil plantado o
sincronizado por otra parte es el vector realista.

**Corrección** (mínima parcheada, sin desactivar nada):

| paquete | antes | después |
|---------|------:|--------:|
| `rusqlite` | 0.37.0 | **0.41.1** |
| `libsqlite3-sys` | 0.35.0 | **0.39.1** (SQLite 3.54.1) |

Cambio de código: 1 línea (`PAGE_SIZE as i64 + 1` — rusqlite 0.41
quitó `impl ToSql for usize`). Verificación: check/test/fmt/clippy
**verdes** (42/42 tests del policy) y `cargo audit` posterior:
**0 vulnerabilidades, 0 warnings**.

Se tomó la línea mínima parcheada (0.41.x) en vez de 0.43 para limitar
el riesgo de churn de API; declarado en límites.

## Hallazgo 2 — auditoría automatizada completa

10/10 lockfiles: **0 vulnerabilidades, 0 warnings** tras el fix
(raíz, 5 labs, profiler, benchmark, stress-engine, policy). Un job
nuevo en `corex.yml` (`security-audit`) repite esto en cada push.

## Revisión manual — clases clásicas

| clase | superficie | veredicto | evidencia |
|-------|-----------|-----------|-----------|
| **inyección SQL** | `policy/src/storage.rs` | **seguro por construcción** | todo parametrizado (`params![]`, `[id]`); `suggest()` acota a 512 chars, rechaza control-chars, usa `instr()` (literal: `%`/`_` no son comodines) y LIMIT en ventanas de 256/512 |
| **path traversal** | `policy/src/downloads.rs` | **protegido con tests** | `unsafe_name()` rechaza `..`, absolutos, control-chars y bidi overrides (test `restricts_untrusted_names`); `safe_dir()` exige contención en el perfil con checks de drive/prefijo (`GetDriveTypeW`); `publication_does_not_replace_existing_files` |
| **FFI / unsafe** | `policy/src/storage_ffi.rs` (10 sites) | **contrato validado** | null + alineación + longitud (≤32767) + path absoluto antes de dereferenciar; `catch_unwind` en cada entrada; sin memoria del caller retenida |
| **buffers C++** | `tests/temporary_profile_test.cpp:47` | **acotado** | único `memcpy` con guard `size() >= 4095` → dentro de `wchar_t[4096]` |
| **secretos** | árbol completo | **0 matches** | patrones `ghp_*`, `sk-*`, `AKIA*`, private keys, `github_pat_*` → ninguno |
| **flags inseguros** | árbol completo | **0 en código** | `--no-sandbox`, `disable-web-security`, `ignore-certificate-errors`… solo aparecen en docs como prohibición (regla de misión respetada) |
| **cripto propia** | árbol completo | **no hay** | cero md5/sha1/des/rc4/`thread_rng`; credenciales → DPAPI del SO |
| **higiene de evidencia** | artefactos committeados | **sin rutas de usuario** | `redact_path()` (profiler) sustituye `%LOCALAPPDATA%`/`%APPDATA%`/`%USERPROFILE%` con match por frontera de path (tests en `model.rs`); artefactos CORE-X re-redactados en este bloque |

## Límites declarados

- cargo-audit solo ve crates Rust de los lockfiles: el C++ de CEF y
  las DLL del sistema quedan fuera (allí: Bloque F, 44/44, y el
  sandbox de Chromium).
- Las greps no prueban ausencia de bugs de lógica: la revisión cubre
  las clases nombradas con la evidencia citada por clase.
- La DB de advisories se descarga en cada corrida; el job de CI la
  re-ejecuta en cada push (así una advisory nueva que afecte aparece
  sin tocar el repo).
- `rusqlite 0.43` existe; se eligió 0.41 (mínimo parcheado).

## Lecciones de método

1. **Una vulnerabilidad real en una misión de rendimiento**: el
   bloque de seguridad estaba "limpio a la vista" y encontró una
   fuga de memoria por diseño de SQLite. Sin cargo-audit, esta
   habría pasado inadvertida.
2. **`--deny warnings` en CI**: además de vulnerabilidades, falla
   con crates abandonados/unsound/yanked — una advisory nueva bloquea
   el push siguiente.
3. **Upgrades mínimos parcheados**: 0.37→0.41 (no 0.43) acota el
   superficie de cambios de API a 1 línea de código.

## Artefactos

| Archivo | Qué es |
|---------|--------|
| `docs/corex/evidence/security-audit-report.json` | evidencia completa (antes/después, 10 lockfiles, revisión manual) |
| `spikes/cef-shell/policy/Cargo.toml` + `Cargo.lock` | fix de RUSTSEC-2026-0459 |
| `spikes/cef-shell/policy/src/storage.rs` | adaptación a rusqlite 0.41 (`ToSql` para `usize` eliminado) |
| `.github/workflows/corex.yml` | job `security-audit` (todos los lockfiles en cada push) |
