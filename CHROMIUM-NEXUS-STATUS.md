# CHROMIUM NEXUS — Estado

- Base: `mission-028/atlas` (fusionada)
- Rama: `mission-043/chromium-nexus` (desde `mission-027/fortress-stability`)
- Directorio: `Desktop/NORT-Fortress`
- Fecha: 2026-12-02

## Recuperado

- Build CEF completo ya compilado en `NORT-Builds/M0027-Fortress/build/package`
  (NORT.exe, NORT-Connected.exe, nort-profile-cleaner.exe). CTest 5/5.
- Reproducciones: ciclo 2 de `smoke -Persistent` (raza de reapertura) y
  `smoke -Connected` (Tab count did not reach 2).

## Hecho (P5/P6 — Rust, privacidad, recuperación)

- `privacy.rs`: permisos por sitio (cámara/micrófono/ubicación/notificaciones),
  inventario local por host y borrado selectivo. Tabla `site_permissions` (v6).
- `recovery.rs`: backups locales acotados (máx 5) con checkpoint WAL y
  recuperación sin destruir el perfil dañado (`.corrupt`).
- `storage.rs`: migración v6 + índice `idx_visits_url` (protegido si no hay
  tabla `visits`).
- `storage_ffi.rs`: ops `PrivacyGet/Set/Inventory/Clear` y `Backup`; el worker
  abre con `open_or_recover` (auto-recuperación al arrancar).
- Verificación: `cargo fmt --check` OK · `cargo test` **53 passed, 0 failed**.

## Pendiente (P0/P1/P2/P3/P4/P7)

- P0 Connected: fallo de cierre de pestañas y raza de reapertura (ciclo 2).
  Requiere instrumentación CEF; se coordina con Agente 4.
- P1 Extensiones MV3: investigar APIs CEF 156, instalación autorizada,
  content scripts, service workers, persistencia. No usar chrome://extensions
  como prueba.
- P2 uBlock Origin Lite: compatibilidad real, sin MV2 en Chromium viejo.
- P3 Google: Search/Gmail/YouTube/Drive/Docs/Meet con mecanismos oficiales.
- P4 Windows: asociaciones, Jump Lists, instalador/portable, actualización.
- P7: build completo + CTest + matriz de compatibilidad real.

## Entrega

- Rama `mission-043/chromium-nexus` en origin.
- SHA256 de artefactos en `NORT-Builds/M0027-Fortress/SHA256SUMS.txt`.