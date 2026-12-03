# FORTRESS OVERCLOCK — Handoff (Agente 2 · M0080)

Rama `mission-080/fortress-overclock` desde ec2e91b. Build `nort/build/titan-candidate`.
Harness `tools/cpu-oblivion/compare_active.py` (misma página activa rAF+scroll+input,
medidor canónico ProcessTree, sin segundo medidor; lanza NORT o Chrome con perfil aislado).

## Fase 2 — Comparación equivalente NORT vs Chrome (misma carga, 6 núcleos)

| Pasada | NORT media | NORT p95 | Chrome media | Chrome p95 |
|---|---:|---:|---:|---:|
| 1 | 1.72%* | 8.26 | 9.41 | 15.71 |
| 2 | 9.54% | 11.59 | 9.84 | 20.07 |

\* Pasada 1 NORT con ventana no foreground (oclusión/throttling) → atípica.
Igualando foreground: **NORT ≈ Chrome** (9.54 vs 9.84 media; p95 NORT 11.59 < Chrome 20.07).
Chrome lanza 3 renderers (~3.3+3.2+2.0%); NORT 2 procesos (~0.8+0.6%).

## Conclusión (con evidencia)

- **NORT NO consume significativamente más que Chrome** en carga activa idéntica; está a la par
  (ligeramente mejor p95). Los picos 20–30% son del contenido/Chromium y también ocurren en Chrome.
- No hay sobrecarga NORT evitable en renderer/GPU atribuible a nuestro código.
- Limitación de la medición: varianza por foreground/oclusión; próximas pasadas deben activar la
  ventana de ambos (AppActivate) y hacer ≥3 pasadas de varios minutos.

## Siguiente (Fase 3/4)

- Activar ventana en el harness y repetir 3× (varios min) para cifras definitivas.
- Probar Chrome runtime vs Alloy y config de compositor con A/B individual (sin flags masivos).
- 144 Hz: medir frames producidos/presentados/descartados con tracing; no reducir FPS.

## Reglas

Sin reducir FPS/resolución/seguridad; sin flags masivos; sin benchmarks inventados; evidencia
local en reports/ (ignorado); sin tocar main/acceso directo; turno coordinado con Agente 4.