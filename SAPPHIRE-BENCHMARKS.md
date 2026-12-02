# SAPPHIRE BENCHMARKS — M0056

## CPU minimizado (machine %, normalizado por procesadores lógicos)

| Build | Rep 1 | Rep 2 | Rep 3 | Rango |
|-------|-------|-------|-------|-------|
| M0051 (pre-sapphire) | 0,260 | 0,260 | 0,195 | 0,19–0,26% |
| M0056 Sapphire | 0,217 | 0,217 | 0,174 | 0,17–0,22% |

- Sin regresión; ligera mejora por redondeo/consistencia.
- Condiciones: 12 s, ventana minimizada real, perfil sintético aislado, 1 pestaña cargada + 4 diferidas.

## Memoria (arranque)

- Working set: 164 MB (Sapphire).

## Tests

- ctest 15/15 · Rust 65/65.

## Hardware

- Windows 10/11, MSVC 14.44, CEF 156, Rust 1.100.