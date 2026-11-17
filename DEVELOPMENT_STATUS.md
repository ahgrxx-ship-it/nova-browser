# Estado de desarrollo de NORT Browser

Actualizado el 17 de noviembre de 2026.

NORT Browser, antes NOVA Browser, conserva la base Rust 0.2.0 y la
documentación de OpenCode. El paquete y el ejecutable se llaman
`nort-browser`. El repositorio privado conserva el nombre `nova-browser`.
El motor, la interfaz nativa, la persistencia y los benchmarks siguen pendientes.

## Validación de la base

- La [PR #1](https://github.com/ahgrxx-ship-it/nova-browser/pull/1) se detuvo
  en formato. Rustfmt reordenó las líneas de las firmas en
  `src/resources/metrics.rs` y `src/resources/policy.rs` sin cambiar su lógica.
- El primer `cargo test` local detectó que un salto de línea al final de
  una dirección desaparecía antes de la validación. Rechazar caracteres de
  control antes de recortar espacios resolvió la prueba existente.
- En Windows x64, con Rust 1.100.0 aislado, pasaron `cargo fmt --check`,
  `cargo check --locked` y `cargo test --locked` (21 pruebas unitarias).
  El flujo de CI reutiliza la configuración de la PR #1 y el lockfile.
- El estado de CI para cada commit se consulta en la PR correspondiente.

## Siguiente tarea

En un entorno Windows compatible con el paquete elegido, fijar una
distribución binaria de CEF y compilar y ejecutar su ejemplo oficial con
sandbox. Si pasa, implementar la primera ventana con una pestaña y la barra
de direcciones según [CEF-SPIKE-PLAN.md](CEF-SPIKE-PLAN.md). Registrar la
evidencia en `ENGINE-SPIKE.md`. El archivo de licencia MIT y la disponibilidad
legal de la marca siguen pendientes de revisión.
