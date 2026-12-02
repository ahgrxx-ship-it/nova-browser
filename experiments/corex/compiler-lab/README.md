# compiler-lab — LTO / CGU / PGO medido (Bloque G)

Mide qué gana `nort-browser` con cada optimización de compilación, en un
binario aislado que ejercita el código real (omnibox, navegación, política
de pestañas) con semilla fija.

Informe: [`docs/corex/compiler-lab.md`](../../../docs/corex/compiler-lab.md).
Evidencia: [`docs/corex/evidence/compiler-lab-report.json`](../../../docs/corex/evidence/compiler-lab-report.json).

## Uso

```powershell
# Corre las 6 configuraciones, escribe el JSON y imprime la tabla
cargo run --release --locked --manifest-path experiments/corex/compiler-lab/Cargo.toml `
  --bin corex-runner -- --runs 9 --entries 500000 `
  --json docs/corex/evidence/compiler-lab-report.json

# Solo una configuración
... -- --only lto-fat --entries 500000
```

Cada configuración usa su propio `--target-dir`
(`target/corex-<nombre>/`), así que **todos los builds son limpios** — si
quieres medir el build otra vez, borra esos directorios primero; un
rebuild incremental no sirve como medición.

## Salida

- Tabla con `build_ms`, tamaño, mediana de las corridas, CV y Δ vs
  `baseline`.
- `checksum: ... TODAS IDENTICALES` — comprobación de que ninguna
  configuración cambió el comportamiento. Si hay discrepancias, el
  experimento es inválido y el runner sale con código 1.
- JSON con los tiempos crudos de cada corrida.

## Configuraciones

| name | flags |
|------|-------|
| `baseline` | defaults de Cargo |
| `lto-thin` | `CARGO_PROFILE_RELEASE_LTO=thin` |
| `lto-fat` | `CARGO_PROFILE_RELEASE_LTO=fat` |
| `cgu1` | `CARGO_PROFILE_RELEASE_CODEGEN_UNITS=1` |
| `thin-cgu1` | ambos |
| `pgo` | `-Cprofile-generate` → workload → `-Cprofile-use` |

PGO construye dos veces (instrumenta, ejecuta para recoger `.profraw`,
recompila con el perfil). Si falla, la config queda marcada con `error` en
el JSON y el runner sigue con la siguiente.

## Nota de método

La primera corrida (50 000 entraciones) dio CV del 1,9–5,0 % sobre medianas
de 36–41 ms: **las diferencias estaban dentro del ruido**. Con 500 000 el
CV bajó al 1,0–2,5 % y las diferencias quedaron por encima. Revisa siempre
el CV antes de creerte un porcentaje.
