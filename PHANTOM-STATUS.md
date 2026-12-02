# PHANTOM — Estado (Absolute Zero)

- Rama: `mission-047/phantom-absolute-zero` (base `7b2702a`, incluye Atlas + Fortress + Nexus)
- Directorio: `Desktop/NORT-Fortress`
- Build: `Desktop/NORT-Builds/M0027-Fortress/build/package`
- Fecha: 2026-12-02

## Checkpoint verificado

- `cargo test` policy: **53 passed, 0 failed**.
- CTest: **5/5** (page_commands, temporary_profile, tab_manager, credential_vault, package_members).
- Build CEF completo Release OK (NORT.exe, NORT.dll, NORT-Connected.exe).
- `cargo audit` policy: 0 vulnerabilidades.

## Reproducir build (exacto)

```
$cm="C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$cef="C:\Users\Admin\Desktop\NORT-Builds\M0026-Phantom\cef_binary_156.0.32+g3d1f4ab+chromium-156.0.8078.109_windows64_minimal"
$build="C:\Users\Admin\Desktop\NORT-Builds\M0027-Fortress\build"
& $cm -S spikes/cef-shell -B $build -A x64 "-DCEF_ROOT=$cef" "-DCARGO_EXECUTABLE=$env:USERPROFILE\.cargo\bin\cargo.exe"
& $cm --build $build --config Release --parallel
& ctest --test-dir $build -C Release
```

## Hashes (SHA256)

- NORT.dll `079EA9DEBFE10B63D8B8AAEB7D066B87483335A901D24599E7E2D3ACB5E166CD`
- NORT.exe `9C24850C74B223CC019E2631FCC5B29EC177812D27161538F9EB3EC1E69C8EEF`
- `SHA256SUMS.txt` (18 archivos) en `NORT-Builds/M0027-Fortress/`.

## Pendiente (para otro agente)

- CPU reposo/minimizado/navegación: medir con ETW/WPR por proceso e hilo (no medido aún).
- Instant Engine: instrumentar arranque (proceso→omnibox→primera interacción).
- Feather/GameSense: validar políticas adaptativas por RAM (4/8/16/32 GB).
- Memoria: auditar cachés ilimitadas y clones FFI.
- Integrar Verde/Sentinel/Spectre/Fortress sin fusionar en main.