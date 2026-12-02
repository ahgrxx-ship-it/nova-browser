# LIMITLESS — benchmarks

## Reglas

1. Cada cifra sale de un comando reproducible en este repositorio.
2. Se mide la ruta real que usa el navegador (misma función que llama el
   trabajador de almacenamiento), no una copia del algoritmo.
3. No se suman porcentajes de mejoras aisladas ni se presentan microbenchmarks
   como mejoras del navegador completo.
4. Lo que no se pudo ejecutar se marca como **pendiente**, nunca como medido.

## Host actual

Linux (Cloud), sin Windows. Los números son de Rust/SQLite sobre este host:
sirven para comparar **antes/después** de la misma máquina y no pretenden
predecir un portátil concreto.

## B1 — Inventario de privacidad

Comando:

```bash
cd spikes/cef-shell/policy
cargo test --locked inventory_and_clear -- --nocapture
```

Fixture: 20.000 filas en `visits` repartidas entre `a.example` y `b.example`,
insertadas en una transacción. Se mide `privacy::inventory`, que es la función
que ejecuta el panel al abrirse.

| Implementación | Tiempo |
|---|---|
| Previa: `SELECT url` + `host_of` por fila + `BTreeMap` con clon del host | 112,7 ms |
| Actual: `GROUP BY host` sobre índice + contadores movidos | **2,26 ms** |

Razón del cambio: el trabajo pasó de O(filas × parseo de URL) a O(hosts) con un
recorrido de índice; el parseo ocurre una sola vez, al escribir la fila.

## B2 — Borrado selectivo de un sitio

Mismo test. Se borra `a.example` (10.000 visitas) y se comprueba que
`b.example` conserva las suyas.

| Implementación | Tiempo |
|---|---|
| Previa: un `DELETE` autocommit por fila (10.000 fsync con `synchronous=FULL`) | 80,3 ms |
| Actual: una transacción con `DELETE … WHERE host=?` (1 fsync) | **17,2 ms** |

En un disco con fsync más lento que este host la diferencia crece, porque el
trabajo durable pasó de O(filas) a O(1) por sitio.

## B3 — Coste de mantener el host

`visit()` parsea el host una vez por navegación (misma función que ya usaba el
historial para validar). Es O(longitud de la URL), sin asignaciones extra: el
`String` se mueve a SQLite como parámetro.

## Pendiente (bloqueado, no medido)

- Arranque frío/caliente, primera ventana, primera página interactiva.
- CPU en reposo y minimizado; CPU durante navegación, vídeo y cambio de pestaña.
- Memoria privada/working set/commit con 5 pestañas ligeras.
- Restauración de sesión con 20/50 pestañas.
- Comparación con Chrome/Edge en el mismo equipo.
- Procesos residuales tras el cierre.

Todo esto exige el candidato compilado en Windows (`build.ps1` + `ctest` +
`tests/sentinel/run_all.py`), que este entorno no puede ejecutar.
