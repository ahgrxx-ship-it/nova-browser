# SENTINEL — estado de garantía de calidad (M0036 Omega)

Rama: `mission-030/sentinel` desde `mission-028/atlas` (85a46ad).
PR borrador: #21.
Issues abiertos por Sentinel: #22 (CI CEF), #23 (CORE-X), #24 (CI intermitente),
#25 (sidebar layout), #26 (maximización ⚠️ CRÍTICO).
Fecha: 2026-12-02.

## Bugs detectados (resumen ejecutivo)

| Prioridad | Nº | Descripción | Responsable |
|---|---|---|---|
| 🔴 Alta | #26 | Ventana maximizada no rellena la pantalla (CEF no se adapta al resize) | Codex/Atlas |
| 🟡 Media | #25 | NortSidebar se superpone al renderer CEF (layout Win32) | Gravity/Eclipse |
| 🟡 Media | #22 | CI: Bootstrap timeout + cargo --offline impide empaquetar | Codex |
| 🟡 Media | #23 | CI CORE-X: stability.rs fugas de memoria en omnibox/row churn | Agente 4 |
| 🟢 Baja | #24 | Rust foundation CI intermitente (mismo commit falla y pasa) | Codex |

## Resultados de pruebas sobre M0028-Atlas

| Suite | Pasados | Fallos | Informativos | Notas |
|---|---|---|---|---|
| P0 lifecycle | 5/5 | 0 | 0 | Arranque, controles, cierre, residuales |
| P1 window | 3/6 | 0 | 3 | F11, foco, Ctrl+F — sin fallo real |
| Fase A smoke | 9/10 | 0 | 1 | Redirect, persistencia, residuales |
| Fase B visual | 13-14/16 | 1 | 1 | Bug #26 detectado; refs de regresión creadas |

## Sistema de pruebas (`spikes/cef-shell/tests/sentinel/`)

| Archivo | Fase | Cobertura |
|---|---|---|
| `sentinel_lib.py` | — | Librería Win32: ventanas, rects, hijos, solapes, pantalla, teclas, capturas, procesos, informes |
| `test_p0_lifecycle.py` | P0 | Arranque, controles en límites, cierre limpio, residuales |
| `test_p1_window.py` | P1 | Maximizado, restauración, F11, foco, Ctrl+F |
| `test_phaseA_smoke.py` | A | Boot, navegación, pestañas, redirecciones HTTP, persistencia, residuales |
| `test_phaseB_visual.py` | B | Capturas PrintWindow, zoom blanco/negro, solapes sibling, OOB, maximizado, restaurado, F11, regresión MSE |
| `test_phaseC_interface.py` | C | Omnibox, botones nav, Escape, Ctrl+L/T/W, zoom +/-, reset, sidebar |
| `run_all.py` | — | Orquestador secuencial P0+P1+A+B |

## CI Sentinel

`.github/workflows/sentinel-qa.yml`: descarga artifact atlas, ejecuta fases A/B/C,
sube capturas e informes JSON, falla si hay casos con status=fail.

## Restricciones activas

Memoria crítica (~0,7 GB). Fase C no ejecutada en máquina local — código
validado (py_compile OK), ejecución esperando a que se libere memoria.
Sin compilaciones ni builds en ningún momento.

## Siguiente (cuando haya memoria)

1. Ejecutar Fase C localmente y verificar interacción Omnibox/zoom/pestañas.
2. Fase D: fixtures compatibilidad web (formularios, JavaScript, descargas).
3. Fase E: sesiones, perfiles, historial, restauración tras cierre inesperado.
4. Fase F: arranque, CPU/memoria, latencia, Feather.
5. Fase G: caos (ciclos rápidos de apertura/cierre/zoom).
6. Cuando Codex corrija #26: re-test B6 para validar el fix.

## Acceso directo del escritorio

No tocado. Sigue apuntando a M0028-Atlas. Sentinel NO actualiza el acceso
directo — esa validación la hace Codex una vez corregido el bug #26.
