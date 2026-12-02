# M0021 · A2 — Optimización de release medida (Thin LTO + codegen-units=1 + IPO C++)

Fecha: 2026-12-02 · rama `mission-021-024/project-ascension`
Evidencia: `docs/ascension/evidence/startup-{baseline,optimized,ab,ab-part2}.json`

## 1. Configuración probada

| Componente | Baseline | Optimizado |
|------------|----------|------------|
| Rust (`policy`, staticlib) | default (`lto=false`, `codegen-units=16`) | `lto="thin"`, `codegen-units=1` |
| C++ (`nort-spike` → NORT.dll) | `/O2` | `/O2` + IPO/LTCG (`CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON`, `check_ipo_supported`) |
| PGO | — | **NO activado** (CORE-X: +7,3 % regresión) |

## 2. Protocolo (lecciones CORE-X)

1. Build baseline → guardar paquete (`package-baseline`).
2. Aplicar optimización → build optimizado → guardar (`package-optimized`).
3. Reconstruir baseline y **restaurar la config optimizada en el repo**
   (el repo entrega la config ganadora).
4. Medición **intercalada A/B/A/B** (`measure-ab-startup.ps1`), 10 rondas
   por configuración, nunca corridas secuenciales del mismo binario.
5. Perfil experimental independiente (`NORT.liquid` → "NORT Liquid
   Signature"); cierre limpio por proceso; sin otros builds en vuelo
   (`Get-Process cargo,rustc,cl,link` verificado vacío).

Métricas por corrida: proceso → primera ventana visible (ms), working set
a los 2,5 s, CPU total a los 2,5 s.

## 3. Resultados (n=10 intercalado por configuración)

| métrica | baseline | thin+cgu1+IPO | Δ |
|---------|----------|---------------|---|
| ventana (mediana) | **443 ms** (407–847) | **458 ms** (415–1193) | +15 ms (+3,4 %) — dentro del ruido |
| ventana (mínimo) | 407 ms | 415 ms | +8 ms |
| working set (mediana) | 147 420 KB | 147 176 KB | −244 KB (−0,16 %) — paridad |
| CPU arranque (mediana) | 1312 ms | 1297 ms | −15 ms (−1,1 %) — paridad |
| **policy .lib** | 21 261 240 B | 11 308 636 B | **−9 952 604 B (−46,8 %)** |
| **NORT.dll** | 3 637 760 B | 3 583 488 B | **−54 272 B (−1,5 %)** |
| NORT.exe (bootstrap CEF) | 4 367 360 B | 4 367 360 B | 0 (es copia de bootstrap.exe) |
| build incremental | 4,6 min (limpio) | 1,6 min | — |
| CTest | 4/4 | 4/4 | — |

## 4. Veredicto

- **Ganancia de tamaño real y grande** en el binario Rust propio
  (−46,8 % el staticlib; −1,5 % NORT.dll enlazado).
- **Arranque, RAM y CPU: paridad dentro del ruido** (la diferencia de
  +15 ms en mediana no es significativa con solapes 407–847 vs
  415–1193 y n=10; el arranque lo domina la carga de CEF, no el código
  propio). Sin regresión medible.
- **Decisión: mantener `thin` + `codegen-units=1` + IPO/LTCG** por tamaño
  sin costo medible. PGO sigue descartado.
- Hipótesis CORE-X "orden thin-cgu1 > baseline" **no se confirmó ni se
  refutó en arranque** (el arranque no es el workload Rust; el efecto se
  ve en tamaño y en los benchmarks de CPU del policy, ya medidos en CORE-X
  −8,2 %). Declarado así, sin inflar el resultado.

## 5. Reproducción

```powershell
# 1) build + guardar paquete; 2) alternar config; 3) intercalar:
powershell -File tools/ascension/measure-ab-startup.ps1 `
  -PackageA build-ascension/package-baseline -LabelA baseline `
  -PackageB build-ascension/package-optimized -LabelB thin-cgu1-ipo `
  -Rounds 5 -JsonOut docs/ascension/evidence/startup-ab.json
```
