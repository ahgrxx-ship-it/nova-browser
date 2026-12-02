# SENTINEL — estado de garantía de calidad

Rama: `mission-030/sentinel` desde `mission-028/atlas` (85a46ad).
Copia independiente: `C:\Users\Admin\Desktop\NORT-Sentinel`.
PR borrador: #21 (solo tests y documentación).
Issues abiertos: #22 (CI CEF), #23 (CORE-X stability), #24 (CI intermitente).
Fecha: 2026-12-02.

## Acceso y preparación

- GitHub conectado como `ahgrxx-ship-it` (scopes repo, workflow, gist).
- Clon propio creado; rama publicada; sin exponer credenciales.
- Leídos: AGENTS.md, ATLAS-STATUS.md, KNOWN-ISSUES.md, USER_PAIN_POINTS.md,
  EXPERIENCE-QA.md y las pruebas existentes de `spikes/cef-shell/tests`.

## Errores de CI detectados en mission-028/atlas (P0)

| Flujo | Estado | Detalle |
|---|---|---|
| Windows CEF prototype | fallo | `Bootstrap timeout` en 2 pasos; empaquetado rompe por `cargo --offline` (`rsqlite-vfs 0.2.0`). Issue #22. |
| CORE-X tools CI | fallo | `stability.rs`: 2 pruebas de línea base de memoria no vuelven (−48 bytes / 14811 vs 13790). Issue #23. |
| Rust foundation CI | intermitente | mismo commit falla y pasa. Issue #24. |

## Resultados de ejecución local contra M0028-Atlas (P0/P1)

Objetivo: `C:\Users\Admin\Desktop\NORT-Builds\M0028-Atlas\Application\NORT.exe`
(el del acceso directo del escritorio). Perfil sintético en raíz aislada.

**P0 — `report_p0.json`: 5/5 aprobados.**
- Arranque: ventana `NortCefPrototype` "NORT Home" en <10 s.
- Ventana dentro de la pantalla virtual (312,312,1312,1032).
- Controles visibles dentro de los límites de la ventana.
- Cierre limpio: código de salida 0 tras WM_CLOSE.
- Sin procesos residuales de `NORT.exe`.

**P1 — `report_p1.json`: 3 aprobados, 0 fallos, 3 informativos.**
- Maximizado dentro de pantalla (con el voladizo estándar de 8 px).
- Restauración con colocación normal correcta (208,208,1208,928).
- Cierre limpio.
- Informativos (sin fallo demostrado, ampliación pendiente):
  - F11: `IsZoomed` falso; el estado completo se comprobará por captura
    de pantalla contra el monitor en la próxima ronda.
  - Foco: `SetForegroundWindow` desde proceso en segundo plano; el sistema
    lo restringe. Requiere entrada de hilos.
  - Ctrl+F: la barra de búsqueda vive dentro de la superficie CEF, no como
    ventana aparte. Se validará con página de contenido y UI Automation.

Capturas: `boot_home.png`, `p1_maximized.png`, `p1_f11.png`, `p1_ctrl_f.png`
en `qa-run\reports\`. Nota: las capturas WM_PRINT de superficies CEF salen
oscuras (limitación conocida); para la regresión visual se evaluará
PrintWindow con PV_HWNDONLY o BitBlt de pantalla.

## Sistema de pruebas

`spikes/cef-shell/tests/sentinel/`:
- `sentinel_lib.py` — librería Win32 (ventanas, rects, hijos, solapes,
  pantalla virtual, teclas, árbol de procesos, cierre sin kill, informes JSON).
- `test_p0_lifecycle.py`, `test_p1_window.py`, `run_all.py` (secuencial).

## Restricción de máquina

Memoria crítica (~1,1 GB libres durante las pruebas). Ejecutado un solo
navegador por vez, sin compilaciones, sin paralelismo. No se han lanzado
builds de Rust/CEF.

## Siguiente pasos

1. P1 ampliado: DPI 100/125/150, Snap, solapes finos, menús y botones.
2. P2: sesiones, perfiles, favoritos, historial, descargas, restauración
   tras cierre inesperado, fixtures de compatibilidad web.
3. P3: workflow de GitHub Actions propio (sentinel-qa) y validación de cada
   candidato Atlas antes de tocar el acceso directo del escritorio.

## Reglas respetadas

- Sin modificaciones de código productivo.
- Perfiles sintéticos solamente.
- Sin interferir con otros agentes ni sus carpetas.
- Acceso directo del escritorio no tocado (sigue a M0028-Atlas).
