# ffi-audit — sonda de ABI Rust ↔ C++

Bloque F de la Misión 020 (CORE-X). Comprueba la frontera binaria entre el
C++ de `spikes/cef-shell/src` y el Rust de `spikes/cef-shell/policy`: tamaño,
alineación, convención, `noexcept`, enum `Operation` y comportamiento en vivo
de las 13 funciones `#[no_mangle]`.

Informe completo: [`docs/corex/ffi-audit.md`](../../../docs/corex/ffi-audit.md).
Evidencia viva: [`docs/corex/evidence/ffi-audit-report.json`](../../../docs/corex/evidence/ffi-audit-report.json).

## Uso

```powershell
# 1. El staticlib con la MISMA CRT que el build real del spike
$env:RUSTFLAGS = '-C target-feature=+crt-static'
cargo +1.100.1-x86_64-pc-windows-msvc build --release --locked `
  --target x86_64-pc-windows-msvc --manifest-path spikes/cef-shell/policy/Cargo.toml

# 2. Compilar, enlazar y ejecutar (0 = OK, 1 = fallo, 2 = uso incorrecto)
build-probe.bat
.\probe.exe "$env:TEMP\"
```

`build-probe.bat` necesita VS 2022 Build Tools con el componente C++ (usa
`vcvars64.bat`). El binario sale en este directorio y **no se commitea**.

## Cómo leer el resultado

- `FAIL: ...` por stderr → qué comprobación falló.
- Bloque JSON por stdout → `checks` / `failures` / `verdict`.
- Un `static_assert` que no compila → una firma cambió de lado: arreglar el
  C++ o el Rust, según cuál sea el que se desvió.

La primera corrida de desarrollo falló 9 veces por expectativas mal leídas
del auditor (no por bugs del Rust); están documentadas en el informe como
tabla de lecciones.
