# FORTRESS-BREAKTHROUGH — Handoff (Agente 2 · M0076)

Rama `mission-076/fortress-breakthrough` desde 82fbad6 (final-strike) + mis commits.
Build `nort/build/titan-candidate` (final-strike). Sin tocar main/acceso directo.

## Evidencia nueva (medida, no inventada)

Harness `tools/cpu-oblivion/active_page_probe.py` (página local con rAF continuo +
scroll programático + input; proxy reproducible de ChatGPT/Google) + medidor canónico
`cpu_tree_probe.py` (árbol completo, media/mediana/p95/p99).

- Página activa 30 s: árbol media **10.97% / p95 13.89% / p99 14.13%**.
  - Proceso renderer ~5.5% · proceso GPU ~4.8% · **browser NORT 0.61%**.
- Idle (final-strike): 0.572% (competitivo).
- VP9 1080p 45 s: 1.47% (0 dropped). AV1: 7.91% (software).

## Hallazgos de auditoría (código)

- `OnTitleChange`/`OnLoadingStateChange` ya son **incrementales** (`SetTabTitleFor`/
  `SetTabLoading`), no `RefreshTabs` completo → sin rebuild redundante por evento.
- `MessageHook` es **thread-local** (`GetCurrentThreadId`), no global → sin coste de hook global.
- Render windowed (`SetAsChild`): NORT no copia fotogramas.
- Browser process NORT <1% en carga activa; el coste está en renderer/GPU de Chromium
  (layout/paint/compositing a 144 Hz) y en decode AV1 por software.

## Conclusión

La CPU activa/peaks 20–30% no proviene de código NORT (browser <1%). Es contenido/Chromium
(compositing a 144 Hz + AV1 software). No hay sobrecarga NORT evitable en las rutas audited.

## Palancas legítimas restantes (requieren integrador/turno)

1. Preferir VP9 (HW) sobre AV1 sin falsear capacidades (negociación de formato).
2. Distribución CEF con H.264/AAC (licencias/redistribución) → H.264 HW.
3. Perfilado con stacks (WPR/WPA) en sesión interactiva para atribuir por función si se
   demuestra sobrecarga NORT; hasta ahora browser <1% lo descarta.

## Siguiente

Coordinar con Agente 4 la integración; no se declara CPU activa resuelta. Evidencia local en
reports/ (ignorado). Turno de build/benchmark coordinado.