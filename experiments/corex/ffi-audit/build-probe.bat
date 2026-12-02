@echo off
rem CORE-X · Bloque F — compila y enlaza la sonda ABI contra el staticlib de Rust.
rem Reproduce el camino real: MSVC x64, CRT estatica (/MT) igual que
rem RUSTFLAGS=-C target-feature=+crt-static en el build del policy.
setlocal
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
  echo vcvars64 failed
  exit /b 1
)
set POLICY_LIB=%~dp0..\..\..\spikes\cef-shell\policy\target\x86_64-pc-windows-msvc\release\nort_spike_policy.lib
if not exist "%POLICY_LIB%" (
  echo missing policy lib: %POLICY_LIB%
  exit /b 1
)
cl.exe /nologo /std:c++20 /EHsc /O2 /MT /DNOMINMAX /Fe:"%~dp0probe.exe" /Fo:"%~dp0probe.obj" "%~dp0probe.cc" /link "%POLICY_LIB%" psapi.lib userenv.lib ntdll.lib dbghelp.lib synchronization.lib ole32.lib dwmapi.lib d2d1.lib shell32.lib uuid.lib comdlg32.lib advapi32.lib ws2_32.lib bcrypt.lib kernel32.lib
exit /b %ERRORLEVEL%
