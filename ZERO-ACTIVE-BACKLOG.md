# ZERO ACTIVE — Backlog (CPU activa, priorizado)

## P0 (hecho)
- [x] Microbench ops SQLite activas (visit/bookmarked/list/suggest).
- [x] Baseline real registrado (suggest 420µs, visit 1.08ms).
- [x] 58 tests OK.

## P1 (evitable, mi área)
- [ ] `suggest`: reducir escaneo (índice FTS/caché acotada) sin perder resultados.
- [ ] `visit`: agrupar escrituras / WAL autocheckpoint afinado (coordinar Fortress, no bajar durabilidad).
- [ ] `list`: confirmar que usa PK (sin ORDER BY costoso).
- [ ] FFI: evitar copias UTF-16 en rutas activas (parche delimitado, Verde).

## P2 (coordinado)
- [ ] Chromium tracing por proceso/hilo (Agente 4/Verde).
- [ ] YouTube decodificación HW (D) — no asumir AV1.
- [ ] NORT Shield coste on/off (Spectre).
- [ ] Validación comparativa NORT/Chrome/Edge (J).

## Reglas
No bajar resolución/FPS, no desactivar JS/GPU/sandbox/TLS, no manipular benchmarks.