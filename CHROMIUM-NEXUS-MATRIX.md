# CHROMIUM NEXUS — Matriz de compatibilidad (evidencia real)

Fecha: 2026-12-02 · Rama `mission-043/chromium-nexus` · CEF 156.0.32

## Verificado (automático, reproducible)

| Área | Estado | Evidencia |
|---|---|---|
| Build completo CEF | OK | NORT.exe/NORT.dll/NORT-Connected.exe; CTest 5/5 |
| Integridad SQLite (WAL/FULL/FK/quick_check) | OK | 53 tests Rust; bench WAL 3.9x vs default |
| Recuperación de perfil dañado | OK | `recovery::open_or_recover` + tests (backup acotado, `.corrupt`) |
| Permisos por sitio (Privacy Center) | OK | `privacy` tests (cámara/mic/ubicación/notif, inventario, borrado) |
| Historial/favoritos/restauración (Alloy) | OK | `smoke -Persistent` ciclo 1 (HTTPS, favoritos, sesión, cierre) |
| Aislamiento de red (AppContainer) | OK | smoke verifica NetworkService con AppContainer |
| Dependencias Rust | OK | `cargo audit` 0 vulnerabilidades |

## Fallido / pendiente (con causa)

| Área | Estado | Causa / siguiente paso |
|---|---|---|
| Reapertura perfil persistente (ciclo 2) | FALLA | Raza en restauración CEF (Home ready/frame). Requiere instrumentación GUI; coordinar Agente 4. |
| Connected (Chrome Runtime) cierre/pestañas | FALLA | `smoke -Connected` no alcanza recuento de pestañas esperado; strip/control difiere en Chrome Runtime. No sustituir Alloy. |
| Extensiones MV3 | PENDIENTE | Investigar APIs CEF 156; instalación autorizada, content scripts, SW, persistencia. chrome://extensions no es prueba. |
| uBlock Origin Lite | PENDIENTE | Compatibilidad real; sin MV2 en Chromium viejo; coordinar NORT Shield. |
| Google (Search/Gmail/YouTube/Drive/Docs/Meet) | PENDIENTE | Requiere cuenta autorizada y mecanismos oficiales; sin suplantación. |
| Windows (asociaciones/Jump Lists/instalador) | PENDIENTE | Heredado de Atlas; validar en CI. |
| TLS/sandbox/aislamiento entre sitios | PARCIAL | AppContainer verificado; auditoría TLS pendiente. |

## Entrega

- Commit: `91454b6` (rama `mission-043/chromium-nexus`, en origin)
- Paquete: `NORT-Builds/M0027-Fortress/build/package`
- SHA256 NORT.dll: `079EA9DEBFE10B63D8B8AAEB7D066B87483335A901D24599E7E2D3ACB5E166CD`
- SHA256 NORT.exe: `9C24850C74B223CC019E2631FCC5B29EC177812D27161538F9EB3EC1E69C8EEF`
- SHA256SUMS.txt: 18 archivos