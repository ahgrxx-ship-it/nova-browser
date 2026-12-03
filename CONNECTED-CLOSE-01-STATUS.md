# CONNECTED-CLOSE-01 — Análisis y parche (Agente 2 · M0065)

Rama `mission-065/fortress-titan`. Sin tocar `main`, acceso directo, seguridad ni los
permisos async de Codex en `cef_host.cpp`.

## Reproducción (referencia)

`tests/smoke.ps1 -Persistent -Connected -CrossOriginRedirects`, ciclo1 stage=close-tab
expected2 observedunavailable controlValidFalse. SDK156. `DoClose` solo Alloy.

## Flujo de cierre (leído en source)

1. `CloseBrowserTab(id)` → `AfterTransfersClose` → `browser->GetHost()->CloseBrowser(false)`.
2. `DoClose(browser)` → `shell_.PostTabClose(id)` y **devuelve true** (cancela el cierre
   por defecto de CEF sobre el shell).
3. UI: `kFinishTabCloseMessage` → `FinishTabClose(id)` → `DestroyWindow(container)`.
4. `OnBeforeClose(browser)` → borra entrada, `DestroyWindow(container)`, quita tab y, si
   `tabs_.Tabs()` queda vacío, `shell_.Destroy()` + `CefQuitMessageLoop()`.

## Hipótesis descartadas (con evidencia)

- **Chrome style + SetAsChild no soportado**: FALSO. CEF soporta Chrome style con padre
  nativo en Windows (issue #3294, `chrome_child_window::MaybeCreateChildBrowser`). Descartada.
- **`IsReadyToBeClosed` en CloseWindow**: retirada por Codex, no se repite.

## Causa candidata corregida (parche pequeño)

`OnBeforeClose` destruía el shell cuando `tabs_.Tabs()` quedaba vacío **aunque siguieran
browsers registrados** (`browsers_` no vacío). En un cierre multi-pestaña Connected eso puede
destruir el top-level y con él el tabstrip (control inválido) mientras aún hay pestañas vivas.

Parche: destruir el shell **solo si `browsers_.empty()`** (además de popups vacíos y
tabs vacío o cierre de ventana). Cerrar 1 de 3 deja 2 browsers → no destruye. Cerrar la
última → browsers vacío + tabs vacío → destruye. No cambia semántica de cierre de ventana.

No toca `DoClose`, `FinishTabClose`, `RequestActiveClose` ni permisos async.

## Plan de pruebas (tras turno de build de Codex)

1. close 1 de 3 → quedan 2 y navegan.
2. reabrir pestaña cerrada.
3. cerrar 3 → drenan procesos (sin fugas).
4. dos ciclos `-Persistent` (persistencia).
5. tests Alloy intactos (`smoke.ps1` sin `-Connected`).
6. `-CrossOriginRedirects` en Connected sin regresión.

## Estado

Parche publicado para revisión; **no** compilado ni validado (build paralelo de Codex en curso).
No se declara éxito sin evidencia.