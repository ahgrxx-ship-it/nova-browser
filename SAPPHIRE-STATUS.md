# PHANTOM SAPPHIRE — Estado M0056

Rama: `mission-056/phantom-sapphire` (desde `mission-054/liquid-precision` `eadb617` sobre Unity `518af0b`).
Directorio: `Desktop\NORT-Precision`.
Build: `Desktop\NORT-Builds\M0056-Sapphire\build\package`.

## FASE B — Integración de tokens en el navegador real

- `native_shell.cpp` ahora incluye `liquid_precision.h` y usa tokens centralizados:
  - `kTabRowHeight = Metrics::kTabRow` (40, era 38).
  - `kToolbarHeight = Metrics::kToolbar` (84, era 80).
  - Botones `Px(32)` → `Control::kButton`; cierre `Px(28)` → `Control::kButtonSmall`.
  - Gutter `Px(3)` → `Grid::kHalf`; alto tira `Px(38)` → `kTabRowHeight`.
  - Centrado vertical simétrico con `CenterY(kToolbarRow, kButton/kButtonSmall)`.
- Un solo sistema de tokens (paleta + `Metrics` + `precision::{Grid,Icon,Control,Motion}`).
- Fix de shadowing preexistente (`tab` int ocultaba `tab` RECT) → `tab_id`.

## FASE J — CPU Subzero (medición)

CPU minimizado (3 rep, 12 s, perfil aislado):
- 0,217% / 0,217% / 0,174% → **0,17–0,22%** (sin regresión vs 0,19–0,26%).

## FASE L — Validación

- Build Release OK (MSVC/CEF).
- ctest: **15/15** · Rust: **65/65**.
- Arranque real OK (vivo, 164 MB WS).
- Sin timers gráficos nuevos; sin animación continua.

## Hashes

- NORT.exe SHA256 `9C24850C74B223CC019E2631FCC5B29EC177812D27161538F9EB3EC1E69C8EEF`
- NORT.dll SHA256 `1C9E0656977F8334DC96F0122C70C533FBFB3FA966FC62F53BBA5CDF99E382D6`

## Pendiente

- Capturas reales (Home/pestañas/omnibox/DPI) y corrección de asimetrías restantes.
- Validación DPI 100–200% y maximizar/restaurar.
- No se actualiza el acceso directo (competición visual).