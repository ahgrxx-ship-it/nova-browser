# CORE-X REACTOR — BENCHMARKS

Fecha: 03/12/2026 · Rama `mission-066/core-x-reactor` · máquina compartida (6 lógicas,
GTX 1650). Todas las corridas: URL `https://www.youtube.com/watch?v=LXb3EKWsInQ&autoplay=1&mute=1`,
ventana 1000×740, CPU% = suma árbol sobre capacidad total (100 % = 6 lógicas).
Evidencia cruda: `docs/reactor/evidence/**` (CSV + `conditions-*.json` por corrida).

## 1. Tabla completa de corridas (recomputada desde los CSV)

| Corrida | Condición | Reproducción | NORT media / p50 / p95 / máx | Veredicto |
|---|---|---|---|---|
| `baseline-youtube-1` (05:19, 90 s) | MSBuild ×7 + residuo NORT ajeno | sin verificación | 0,25 / 0,00 / 1,04 / 2,08 | **Rechazada**: contaminada, sin prueba de reproducción |
| `baseline-youtube-2` (05:28) | MSBuild activo, trace ON | sin verificación | 1,03 / 0,26 / 4,17 / 12,50 | **Rechazada**: contaminada + trace |
| `yt-4k-1` (05:39) | URL embed (Error 153), MSBuild ×7 | n/a (página rota) | 0,29 / 0,00 / 1,30 / 3,12 | **Rechazada**: URL inválida + contaminada |
| `yt-4k-verified` (05:56, 60 s) | **limpia** (`foreign_builds=''`) | solo captura *before* (sin *after*) | **0,62 / 0,26 / 1,82 / 6,77** | **No utilizable como baseline de reproducción**: el nivel (0,04 núcleos) es incompatible con decode AV1 4K por software → el vídeo no estaba decodificando durante el muestreo |
| `yt-4k-trace` (06:06) | trace ON | *before*/*after* **idénticos byte a byte** → frames no avanzaron | 0,65 / 0,52 / 1,56 / 4,17 | **Rechazada**: reproducción NO avanzó; sirve solo para traza |
| `traceprobe` NORT (watch 45 s) | trace ON, MSBuild/cargo/cl visibles en la ventana | título confirmado | **5,62 (tree) / 1,56 / 23,43 / 32,29** | **Mejor baseline disponible — SESGADO AL ALZA**: incluye overhead de la sonda de trace (que la propia misión marcó como CPU añadida) |
| `traceprobe` Chrome (60 s) | misma ventana, sin sonda | mismo vídeo | **5,33 / 4,43 / 12,24 / 22,91** | Referencia A/B — con confusor de resolución (ver §3) |

## 2. Cifras publicadas en el checkpoint — procedencia

- **NORT media 5,62 % · p50 1,56 % · p95 23,43 % · máx 32,29 %** = corrida `traceprobe`
  (recomputo suma-total: media 5,79; la diferencia 5,62 vs 5,79 es tree-restrictido vs
  suma-total sobre el mismo CSV; p50/p95/máx coinciden exactamente).
- **Chrome media 5,33 % · p50 4,43 % · p95 12,24 % · máx 22,91 %** = `watch-chrome.csv`
  (recomputo exacto).
- **Desglose renderer 3,73 / 17,7 / 28,38** = proceso raíz 4548 de `traceprobe`.
- **Estado de contaminación**: solo `yt-4k-verified` tiene `foreign_builds=''`; el resto
  corrió con MSBuild/cl/cargo de otros agentes (`conditions-*.json` lo prueba).

## 3. Caveats que condicionan cualquier comparación

1. **Trace ON en la corrida NORT headline**: la sonda `NORT_TEST_TRACE=1` añade CPU
   (reconocido en el propio checkpoint). Chrome no tiene sonda → la comparación
   NORT-vs-Chrome sesga en contra de NORT. No existe corrida limpia equivalente con
   reproducción verificada.
2. **Confusor de resolución ABR**: en la ventana del A/B de códec, NORT escaló a
   3840×2160 en ~19 s y Chrome permaneció en 720/1080 → parte del p95 23,4 vs 12,2 es
   diferencia de carga de píxeles, no de eficiencia.
3. **Corridas limpias con CPU sospechosamente baja**: 0,62 % de capacidad total
   (≈3,7 % de un núcleo) es incompatible con dav1d AV1 4K60 → esas corridas no estaban
   decodificando (pausa/fin/búfer). **No citar como «baseline limpia»**.
4. `yt-4k-trace`: PNG *before*/*after* con SHA-256 idéntico → reproducción detenida.
5. Máquina compartida: `cpu_load_pct` 12–90 % según corrida; ningún A/B post-fix llegó a
   ejecutarse (la etapa terminó antes).

## 4. Estado de objetivos M0066

| Objetivo | Estado | Evidencia |
|---|---|---|
| Uso habitual sostenido <15 % | **Cumplido en la única medida válida con reproducción** (5,62–5,79 %, pero con trace ON) | `traceprobe` |
| Aspirar 5–10 % | Sin poder verificar (corridas limpias no reproducían) | §1 |
| Picos p95 ≤15 % | **NO cumplido** (23,43 %) y sin fix aplicado | `traceprobe` |
| Reducir CPU en reposo/minimizado | Sin campaña (etapa cerrada) | — |
| Comparaciones con perfiles equivalentes | Parcial: Chrome equivalente hecho; faltan baseline-limpia y post-fix | §3 |

**Sin benchmarks falsos**: no se publica ningún «antes/después» porque no se landingó
ningún fix de CPU en código de producción (la misión produjo harness + diagnóstico;
la etapa de optimización fue cerrada por directriz antes de aplicar cambios).

## 5. Cómo repetir (cuando alguien retome la etapa)

```powershell
# 1) Confirmar builds ajenos ausentes: Get-Process cl,MSBuild,cmake,cargo,rustc,ninja
# 2) Captura con verificación de reproducción:
powershell -File tools/reactor/capture-threads.ps1 -ExePath <pkg>\NORT.exe `
  -Url "https://www.youtube.com/watch?v=LXb3EKWsInQ&autoplay=1&mute=1" `
  -OutDir docs\reactor\evidence\<nombre> -DurationSec 60 -WarmupSec 40
# 3) exige summary.json con frames_differ=true ANTES de aceptar la corrida
# 4) trace OFF para baseline de CPU; ON solo para trazas
# 5) Analizar: python tools/reactor/analyze_watch.py <csv> --root <pid> --procs <procs.json>
```
