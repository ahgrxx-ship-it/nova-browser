# LIQUID PRECISION — Estado M0054

Rama: `mission-054/liquid-precision` (desde `mission-050/project-unity` `518af0b`).
Directorio: `Desktop\NORT-Precision`.
Propuesta visual para Verde (no modifica su código activo).

## FASE A/B — Auditoría geométrica y Design System

- `liquid_tokens.h` ya centraliza paleta (Obsidiana/Carbon/Grafito/Humo/Plata/
  Texto/Muted) y `Metrics` (filas, radios, spacing, gutter, isla).
- Añadida propuesta `liquid_precision.h` (header-only, sin uso aún):
  - `Grid` — cuadrícula base 4 px (gap 4, gutter 8, section 16).
  - `Icon` — 16/20/24 px por rol (sin iconos ad-hoc).
  - `Control` — filas 40/44, botón 32, cierre 28, radio 10/16, foco 2 px.
  - `Motion` — 90/140 ms discretos, 0 bajo movimiento reducido.
  - Helpers `CenterX/CenterY` para alineación óptica simétrica.

## FASE I — Rendering Zero Waste (CPU)

- Sin animación continua: una transición y parar.
- Sin timers gráficos activos sin movimiento.
- Respeta `SPI_GETCLIENTAREAANIMATION`.
- Mantiene CPU minimizado 0,19–0,26% (verificado en M0051).

## Entrega

- Propuesta compilable (header-only, no rompe build).
- Verde puede incluir `liquid_precision.h` y adoptar tokens por rol.
- No se actualiza el acceso directo (requiere autorización del integrador).

## Pendiente

- Capturas reales (Home/pestañas/omnibox/DPI) cuando haya entorno.
- Adopción por Verde de los tokens en `liquid_paint.cpp`/`native_shell.cpp`.
- Validación DPI 100–200% y resoluciones 720p–4K.