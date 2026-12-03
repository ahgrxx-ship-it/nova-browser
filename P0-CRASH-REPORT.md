# P0 CRASH — "The memory could not be written" (PROJECT UNIFICATION)

## Diagnóstico (evidencia, no suposición)

- WER/Application Error: excepción **0xC0000005**, módulo **libcef.dll**, offset fijo **0x257b0a9**.
- Dumps en `%LOCALAPPDATA%\CrashDumps\NORT.exe.*.dmp` (02/12 08:42/09:02 y 03/12 05:01–05:33):
  **todas** la misma firma 0x257b0a9. No hay segunda firma.
- Causa raíz (ya corregida en `74e68ca`): en Chrome runtime `OnBeforeClose` hacía
  `DestroyWindow(container)` sobre el STATIC padre de una Chrome child window que CEF aún
  referenciaba → AV de escritura en libcef. Mismo offset en close-tab y shutdown.
- Corrección: `OnBeforeClose` oculta el container (`ShowWindow(SW_HIDE)`) en Chrome runtime y
  difiere la destrucción del shell (`PostDestroyShell`→`FinishShellDestroy`); `OnBeforePopupAborted`
  con el mismo criterio. Alloy intacto.

## Verificación en el build del fundador

- `final-strike-candidate/package` (NORT.dll 06:54) **incluye el fix** (fuente
  `origin/mission-075/final-strike-integration` con `ShowWindow(container, SW_HIDE)` + `PostDestroyShell`).
- Pruebas repetidas en ese build: **Connected 2/2** y **Alloy 2/2**, drenaje <100 ms, **sin dumps nuevos**.
- El crash reportado a las 06:28 fue **anterior** al build 06:54 (candidate previo sin fix).

## Acciones

- WER LocalDumps configurado para NORT.exe → `nort/build/dumps` (DumpType=2) para capturar recurrencias.
- Recomendación: usar el candidate 06:54 (con fix). Confirmar con Agente 4 la procedencia del build.
- Commits del fix: `74e68ca` (OnBeforeClose/OnBeforePopupAborted + shell diferido), integrados en
  `mission-075/final-strike-integration` y en mi rama `mission-080/fortress-overclock`.

## No se declara estabilidad absoluta sin recurrencia

Si el fundador vuelve a ver el error con el build 06:54, el dump quedará en `nort/build/dumps` y
se analizará el nuevo offset (distinto de 0x257b0a9 indicaría causa nueva). Hasta entonces, la única
firma observada está corregida y el build candidate la supera en pruebas repetidas.