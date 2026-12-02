# SENTINEL — estado de garantía de calidad

Rama: `mission-030/sentinel` desde `mission-028/atlas` (85a46ad).
Copia independiente: `C:\Users\Admin\Desktop\NORT-Sentinel`.
Fecha: 2026-12-02.

## Acceso y preparación

- GitHub conectado como `ahgrxx-ship-it` (scopes repo, workflow, gist).
- Clon creado y rama propia publicada. Sin exponer credenciales.
- Leídos: AGENTS.md, ATLAS-STATUS.md, KNOWN-ISSUES.md, USER_PAIN_POINTS.md,
  EXPERIENCE-QA.md y las pruebas existentes de `spikes/cef-shell/tests`.

## Errores de CI detectados hoy en mission-028/atlas (P0)

Ejecuciones más recientes (PR de integración, 2026-12-02 06:40 UTC):

| Flujo | Estado | Causa visible |
|---|---|---|
| Windows CEF prototype | fallo | `benchmark_tree.py` lanza `RuntimeError: Bootstrap timeout` en 2 pasos (restauración progresiva; descarga confirmada). El paquete de distribución falla con `cargo --offline` al descargar `rsqlite-vfs 0.2.0` y rompe `package.ps1` ("Could not identify Rust dependency licenses"). |
| CORE-X tools CI | fallo | `stability.rs`: `omnibox_cycles_return_to_baseline` y `row_churn_cycles_return_to_baseline` afirman fugas de bytes que no vuelven a la base (-48 bytes tras 2000 ciclos; 15695 vs 15743). |
| Rust foundation CI | intermitente | Fail/success alternando entre ejecuciones del mismo commit (06:39 fallo, 06:40 éxito). Sospecha de inestabilidad del entorno, no del código. |

Pendiente: abrir issue reproducible con estos datos para el responsable
(Codex para el flujo CEF; CORE-X para stability).

## Sistema de pruebas creado (P0/P1)

`spikes/cef-shell/tests/sentinel/`:

- `sentinel_lib.py` — librería Win32: ventanas por PID, rects, controles
  hijos, detección de superposición y controles fuera de límites, pantalla
  virtual, capturas de ventana, envío de teclas (zoom, F11, Ctrl+F),
  árbol de procesos por ruta de imagen, cierre limpio sin kill y reportes
  JSON.
- `test_p0_lifecycle.py` — arranque (ventana `NortCefPrototype` /
  `NORT Home`), ventana dentro de pantalla virtual, controles dentro de
  límites, cierre limpio con código 0 y procesos residuales de `NORT.exe`.
- `test_p1_window.py` — maximizado dentro de pantalla, restauración, F11,
  foco en primer plano, Ctrl+F (UI de búsqueda de página).
- `run_all.py` — orquestador secuencial con veredicto combinado JSON.

Todos usan perfil sintético (`NORT_TEST_STORAGE_ROOT` sobre raíz nueva y
aislada) y nunca matan procesos: si algo no cierra, queda para inspección.

## Restricción de máquina

El equipo está en memoria crítica (~0,6 GB libres). Por eso:

- No se ha ejecutado aún la suite contra `M0028-Atlas` (el arranque de CEF
  puede desestabilizar el equipo). Se ejecutará en cuanto se libere memoria.
- No se ha compilado nada. Las pruebas se correrán primero contra la build
  existente `C:\Users\Admin\Desktop\NORT-Builds\M0028-Atlas\Application\NORT.exe`.

## Siguiente pasos

1. Ejecutar `run_all.py` contra M0028-Atlas al liberarse memoria.
2. Abrir issues con los fallos de CI (Bootstrap timeout, --offline de
   distribución, fugas de stability, intermitencia Rust foundation).
3. P1 restante: superposiciones de controles, DPI 100/125/150, Snap,
  atajos amplios.
4. P2: sesiones, perfiles, favoritos, historial, descargas, restauración
  tras cierre inesperado, fixtures sintéticos de compatibilidad web.
5. P3: workflow de GitHub Actions propio de Sentinel y validación del
  candidato antes de cualquier cambio del acceso directo del escritorio.

## Reglas respetadas

- Sin modificaciones de código productivo.
- Perfiles sintéticos solamente.
- Sin interferir con otros agentes ni sus carpetas.
- Acceso directo del escritorio no tocado (sigue a M0028-Atlas).
