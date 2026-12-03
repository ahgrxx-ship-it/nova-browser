# M0021 · A6 — Metodología de diagnóstico reproducible

Fecha: 2026-12-02 · rama `mission-021-024/project-ascension`
Objetivo: medir el navegador completo de forma repetible, con las
herramientas de CORE-X (Profiler, Benchmark Lab, Stress Engine) **separadas
de la distribución**.

## 1. Principios

1. **Diagnóstico ≠ distribución.** Ningún monitor, tracer o benchmark se
   compila dentro de `NORT.exe` de entrega; viven en `tools/ascension/` y se
   lanzan externamente.
2. **Sin residentes permanentes.** Ningún proceso de medición queda corriendo
   en segundo plano; cada corrida arranca y termina.
3. **Reproducibilidad:** cada evidencia JSON/MD registra: versión del binario,
   configuración de build, nº de rondas, métrica (mediana + min/max), fecha y
   condiciones (otros procesos de build verificados ausentes).
4. **Ruido primero.** Repeticiones intercaladas A/B; nunca series largas del
   mismo binario (lección CORE-X: deriva térmica/estado).

## 2. Herramientas

| Herramienta | Uso | Archivo |
|-------------|-----|---------|
| `measure-startup.ps1` | proceso → primera ventana visible, WS, CPU | `tools/ascension/` |
| `measure-ab-startup.ps1` | A/B intercalado con mediana por etiqueta | `tools/ascension/` |
| WPR/WPA + ETW | CPU por proceso/hilo, context switches, despertares | perfil `.wprp` propio, fuera del paquete |
| CoreX Profiler / Stress Engine | micro y estrés (mismas cargas, mismo protocolo) | CORE-X (reutilizar, no duplicar) |
| Perfetto / Chromium tracing | rutas CEF/V8 cuando el arranque CEF domina | trazas descartables, no en el paquete |

## 3. Protocolo de corrida

```powershell
# 0) sin builds concurrentes:
Get-Process cargo,rustc,cl,link   # debe salir vacío
# 1) build Release + CTest
# 2) medir (perfiles experimentales NORT.liquid, nunca el perfil del usuario)
powershell -File tools/ascension/measure-ab-startup.ps1 -Rounds 5 ...
# 3) CPU en reposo/minimizado: medir ventana fija (p. ej. 60 s) con
#    Get-Counter '\Processor(_Total)\% Processor Time' muestreando,
#    restando idle baseline; registrar siempre el estado (reposo/min/home).
# 4) guardar JSON en docs/ascension/evidence/ con rutas de usuario redactadas.
```

## 4. Límites declarados

- El arranque está dominado por CEF; las optimizaciones Rust propias se ven en
  tamaño y en CPU del policy, no en el arranque (ver `release-optimization.md`).
- EcoQoS / PGO siguen **fuera** hasta que exista evidencia representativa.
- Los objetivos de CPU (M0023 §17) son objetivos, no resultados: cada
  medición se compara con su baseline medido, nunca con el objetivo.
