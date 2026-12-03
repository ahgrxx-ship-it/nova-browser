# CONNECTED-CLOSE-01 — Causa raíz y corrección (Agente 2 · M0065)

Rama `mission-065/fortress-titan`. Base integrada `origin/mission-068/atlas-nemesis`
(permisos async de Codex intactos). Build propio `nort/build/titan-candidate`.

## Causa raíz (probada)

En el runtime Chrome (`CEF_RUNTIME_STYLE_CHROME` + `SetAsChild`), cada pestaña es una
**Chrome child window** que CEF posee. Al cerrar una pestaña, `OnBeforeClose` llamaba
`DestroyWindow(container)` (el STATIC padre) mientras CEF aún lo referenciaba →
**access violation en libcef.dll (0xC0000005, offset fijo 0x257b0a9)**. Mismo crash en
close-tab y en shutdown. No era la condición de tabs (mi parche defensivo a1cba82 era
insuficiente).

Evidencia: WER Application Error 1000, módulo libcef.dll, 0xC0000005; log de instrumentación
mostrando el último callback antes del crash. Con la destrucción de container desactivada,
el ciclo Connected pasa completo → confirma que `DestroyWindow(container)` es la causa.

## Corrección

- `OnBeforeClose`: en Chrome runtime **no** se destruye el container; se `ShowWindow(SW_HIDE)`
  (CEF lo libera con el cierre del shell). Alloy conserva la destrucción sínbrica.
- La destrucción del shell se **difiere** vía `PostDestroyShell()` (nuevo mensaje
  `kDestroyShellMessage`) → `FinishShellDestroy()` (`shell_.Destroy()` + `CefQuitMessageLoop`),
  para que CEF termine el teardown de las child windows antes de destruir el top-level.
- No se tocan `DoClose`, `RequestActiveClose` (salvo el else sin browsers) ni los permisos async.

## Validación (build titan-candidate, SDK156, CEF 156)

- CTest **16/16**.
- `smoke.ps1 -Persistent -Connected -CrossOriginRedirects -Cycles 2`: **PASS** (ciclos 1 y 2).
- `smoke.ps1 -Persistent -CrossOriginRedirects -Cycles 2` (Alloy): **PASS** (sin regresión).
- `permission_lookup.py --connected`: **PASS**, exit 0 (5000 sitios, BLOCK exacto async, geoloc denegada).
- Drenaje de procesos confirmado (<300 ms) y sin perfiles temporales residuales.

## Build

`nort/build/titan-candidate/package` (NORT.exe, NORT.dll, NORT-Connected.exe, runtime CEF completo).
No se mutó nemesis-candidate ni rebirth. Turno liberado para Phantom.