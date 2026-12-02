# ATLAS OVERDRIVE — Estado M0042

Rama: `mission-042/atlas-overdrive`
Base: `mission-028/atlas` (HEAD `f39fb09`)
Build: `Desktop\NORT-Builds\M0026-Phantom\build\package`

## Integración

- Rama creada desde el último Atlas válido (`f39fb09`).
- Optimizaciones Phantom recuperadas selectivamente (cherry-pick limpio):
  - `a736fd0` — cache PIDs propios (`known_own`) en el observador Feather.
  - `0e68e00` — backoff observador 15 s→30 s al minimizar/ocultar sin consumidor.
- Atlas ya integra Horizon (find bar, tab search, sidebar oculto, menú/zoom).
- Fortress (`mission-027`) divergió de un Atlas antiguo: su fusión regresaría
  find_bar/tab_manager. NO fusionado para mantener el navegador completo.
  Endurecimiento SQLite documentado como disponible para cherry-pick selectivo.
- Sentinel (`mission-030`): harness QA P0/P1 + CI; no fusionado (solo tests).

## Verificación

- Build Release OK (MSVC/CEF).
- ctest: 5/5 (page_commands, temporary_profile, tab_manager, credential_vault,
  package_members).
- Rust policy: 49/49.
- Arranque verificado (proceso vivo, sin sandbox/GPU desactivados).

## Hashes de entrega

- NORT.exe SHA256: `28F2B317CBBF64CCF4F6C4642C8FD0FA89EDE844910AAD46971738FB21F12D31`
- NORT.dll SHA256: `193CC11EA58F3CDE25DDF633C780F6518D5EA38F29B81ED215CE78218AB01E76`

## Acceso directo

- `Desktop\NORT Browser.lnk` actualizado al build integrado (maximizado).
- Build anterior `M0028-Atlas` conservado.

## Pendiente

- ETW/WPR del pico 3–11% en ChatGPT: requiere sesión interactiva real.
- Integración selectiva del endurecimiento SQLite de Fortress (coordinar).
- Benchmarks comparativos Chrome/Edge con cargas equivalentes (3 rep).