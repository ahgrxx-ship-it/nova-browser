# LEVIATHAN — benchmarks

Solo se registran cifras medidas en este host. No hay cifras de arranque,
memoria ni GPU del navegador Windows: ese binario no se puede ejecutar aquí.

## Entorno

- Linux x86_64 Cloud, g++ 13, `-std=c++20 -O2`.
- Rust 1.100.1 fijado; Node 24.22.1.
- Fecha: 2026-12-02.

## Modelo de pestañas (`tab_manager_perf_test`)

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Werror -I src \
  tests/tab_manager_perf_test.cpp src/tab_manager.cpp -o /tmp/tmperf
/tmp/tmperf
```

| Pestañas | 200 búsquedas | 100 reórdenes | Orden por título | 20 escaneos de duplicados |
|---|---|---|---|---|
| 100 | 2 ms | 0 ms | 0 ms | 0 ms |
| 500 | 12 ms | 0 ms | 0 ms | 1 ms |
| 1000 | 23 ms | 0 ms | 0 ms | 3 ms |

Los límites del propio test (250/450/700 ms para búsquedas) se cumplen con
margen. Son estructuras de datos, no renderizadores: no se crean 1.000 vistas.

## Pruebas funcionales

| Suite | Comando | Resultado |
|---|---|---|
| `tab_manager` | `g++ … tests/tab_manager_test.cpp src/tab_manager.cpp && /tmp/tm` | OK (incluye rechazo de desbordamiento de ids) |
| `menu_layout` | `g++ … tests/menu_layout_test.cpp` | `menu_layout: ok` |
| `page_commands` | `g++ … tests/page_commands_test.cpp` | OK |
| `home_settings` | `node tests/home_settings_test.mjs` | `home_settings: ok` |
| `no_sidebar` | `cmake -DNORT_ROOT=$PWD -P tests/no_sidebar.cmake` | `no_sidebar: ok`; fallo inducido verificado |
| `home_csp` | `cmake -DNORT_ROOT=$PWD -P tests/home_csp.cmake` | `home_csp: ok` |
| Rust raíz | `cargo fmt --check && cargo check --locked && cargo test --locked` | 29/29 |
| Rust policy | `cargo test --locked` en `policy/` | 46/46 |

## Arnés pendiente para el integrador

`tests/tab_manager_perf_test.cpp` es el arnés reproducible del modelo. Para el
binario real hacen falta, en Windows con el CEF fijado:

1. `smoke.ps1` con perfil sintético y marca de tiempo hasta primera interacción.
2. Conteo de procesos propios tras cerrar (`Get-Process NORT*`).
3. Memoria privada de cinco pestañas ligeras y CPU en reposo/minimizado.
4. Restauración de 10/25/50 pestañas con tiempo a primera pestaña interactiva.

No se publican resultados de esos puntos hasta ejecutarlos.
