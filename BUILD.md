# REBIRTH Windows build

Source: `<Desktop>/NORT/source/spikes/cef-shell`. MSVC 2022 x64 and Windows SDK
are installed. CMake is bundled under the BuildTools Common7/IDE extensions.
Rust is the existing local MSVC toolchain; no reinstall is required.

Current shared cache (retain until dependency relocation is verified):
`<Documents>/Codex/2026-11-17/hol/work/cef-m014/build-local/cef_binary_156.0.32+g3d1f4ab+chromium-156.0.8078.109_windows64_minimal`.
Rust homes: the same work directory's `nort-rust/rustup` and `nort-rust/cargo`.
Set these only in the build process. Toolchain: stable-x86_64-pc-windows-msvc.

Configure with CMake `-S spikes/cef-shell -B ../build/rebirth-candidate -A x64
-DCEF_ROOT=<shared-cache> -DCARGO_EXECUTABLE=<local-cargo.exe>`.
Build `--config Release --parallel 2`; run CTest against that directory with
`-C Release --output-on-failure`. Run policy/root fmt, check and test with locked
dependencies. Use `tests/smoke.ps1 -Persistent -CrossOriginRedirects` with a fresh
synthetic FixtureRoot, never a personal profile. Sentinel suites live in tests.

Package with `spikes/cef-shell/distribution/package.ps1`, selecting a new output
directory. It requires the already installed Inno Setup 6. Preserve notices,
licenses, sandbox helpers and the entire CEF runtime, not only NORT.exe.
Signed remote updates are unavailable; distribution remains private/manual.
