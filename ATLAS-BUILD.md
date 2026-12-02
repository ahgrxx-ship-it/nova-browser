# Compilación común ATLAS en este PC

Base compartida `origin/mission-028/atlas`. Cada agente conserva su rama,
directorio y build independientes. Solo ATLAS actualiza el acceso definitivo.
No copiar bibliotecas Rust sueltas a un paquete compilado con otro código.

## Dependencias instaladas

- Rust MSVC recuperado en `%USERPROFILE%/Documents/Codex/2026-11-17/hol/work/nort-rust`.
  Sus subdirectorios son `rustup` y `cargo`; el alias local es
  `stable-x86_64-pc-windows-msvc`. Comprobar `rustc -Vv` antes de comparar builds.
- MSVC/SDK y CMake pertenecen a Visual Studio 2022 Build Tools.
- CEF binario fijado `156.0.32+g3d1f4ab`, Chromium `156.0.8078.109`, en
  `work/cef-m014/build-local/cef_binary_156.0.32+g3d1f4ab+chromium-156.0.8078.109_windows64_minimal`.
- Inno Setup instalado en `%ProgramFiles(x86)%/Inno Setup 6/ISCC.exe`.
  No se necesita descargar Chromium ni instalar software global.

## PowerShell desde la raíz de la copia propia

```powershell
$work = Join-Path $env:USERPROFILE 'Documents/Codex/2026-11-17/hol/work'
$env:RUSTUP_HOME = "$work/nort-rust/rustup"
$env:CARGO_HOME = "$work/nort-rust/cargo"
$env:RUSTUP_TOOLCHAIN = 'stable-x86_64-pc-windows-msvc'
$env:PATH = "$env:CARGO_HOME/bin;$env:PATH"
rustc -Vv
rustup target list --installed
$cmake = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/2022/BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
$cef = "$work/cef-m014/build-local/cef_binary_156.0.32+g3d1f4ab+chromium-156.0.8078.109_windows64_minimal"
$build = "$work/atlas-build"
& $cmake -S spikes/cef-shell -B $build -A x64 "-DCEF_ROOT=$cef" "-DCARGO_EXECUTABLE=$env:CARGO_HOME/bin/cargo.exe"
if ($LASTEXITCODE) { throw 'Configure failed' }
& $cmake --build $build --config Release --parallel 2
if ($LASTEXITCODE) { throw 'Release failed' }
& (Join-Path (Split-Path $cmake) 'ctest.exe') --test-dir $build -C Release --output-on-failure
if ($LASTEXITCODE) { throw 'CTest failed' }
```

`atlas-build` corresponde a ATLAS. Horizon, Eclipse, Fortress, Phantom y Sentinel
deben elegir otro nombre de build y configurar desde su propia copia. El CEF
cacheado puede compartirse como entrada. Revisar procesos y avisar de una
compilación pesada antes de iniciarla; limitar el paralelismo en este equipo.
Las variables anteriores afectan únicamente al proceso PowerShell actual.

El paquete ejecutable completo aparece en `$build/package`. Debe conservar
CEF, recursos, locales, avisos y ejecutables auxiliares. `NORT.exe` solo no basta.

## Validación e integración

Usar los manifests raíz y `spikes/cef-shell/policy/Cargo.toml` por separado para
fmt/check/test con `--locked`. Para comprobar el shell usar `tests/smoke.ps1`
con `-Package "$build/package" -FixtureRoot <ruta-nueva-aislada>` y, después,
`-Persistent` o `-Connected`. Nunca usar perfiles personales en esos ensayos.

Las interfaces nativas comunes están en `native_shell.h`, `page_commands.h`
y `cef_page_commands.h`. UI de Eclipse/Horizon llama `BrowserCommands` en el
hilo UI. El adaptador selecciona el navegador CEF activo y rechaza acciones
no disponibles. El almacenamiento y la importación permanecen en el worker
Rust existente. No introducir un segundo almacén ni exponer CEF a páginas web.

El código lógico de Horizon `c1571bb` está revisado como entrega independiente
del scaffold; no equivale a integración del navegador. Antes de consumirlo,
crear el adaptador y probarlo sobre ATLAS, conservando las implementaciones
existentes de importación, pestañas, políticas y SQLite.
