# UNITY — benchmarks

## Medido aquí (Linux, 2026-12-02)

| Prueba | Resultado |
|---|---|
| Rust raíz `cargo test --locked` | 29/29 |
| Rust policy `cargo test --locked` | 55/55 (46 base + 5 nexus + 3 maintenance + 1 feather/phantom) |
| `cargo check --locked --examples` (policy) | OK |
| TabManager 100/500/1000 | búsquedas 2/12/23 ms; reórdenes/orden 0 ms; duplicados 0/1/3 ms |
| `tab_manager`, `menu_layout`, `page_commands` | OK con `-Werror` |
| `home_settings`, `no_sidebar`, `home_csp` | OK |
| YAML del workflow | válido |

Estas cifras describen estructuras de datos y contratos, no el navegador
completo. No se suman ni se presentan como mejora de arranque o memoria.

## Evidencia externa (no reproducida)

- PHANTOM-HANDOFF (M0048): CPU minimizado 0,41–0,43 % → 0,0–0,33 % en su build;
  ctest 5/5; Rust 49/49; SHA256 de su `NORT.exe`/`NORT.dll`.
- FORTRESS-SINGULARITY: pruebas de poda/compactación en `maintenance.rs`.
- CHROMIUM-NEXUS-MATRIX: matriz de compatibilidad de su build.

Se conservan como referencias del agente, no como resultados de este candidato.

## Pendiente de medición real (bloqueado)

1. Arranque frío/caliente hasta primera interacción.
2. CPU en reposo y minimizado del binario unificado.
3. Memoria privada de 5 pestañas ligeras.
4. Restauración de 10/25/50 pestañas.
5. Coste de Feather, bloqueador y extensiones.
6. Cierre sin procesos propios.

Requieren Windows + MSVC + CEF y el mismo hardware para comparar.
