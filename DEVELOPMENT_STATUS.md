# Estado de desarrollo de NORT Browser

Actualizado el 17 de noviembre de 2026.

NORT conserva la base Rust 0.2.0 y el informe de OpenCode. La PR #3 entró en
`main` con el commit de fusión `2e5df2d` después de pasar CI. La PR #1 ya
estaba incluida en su historial. El repositorio privado conserva el nombre
`nova-browser`.

La Misión 003 añade un prototipo aislado en `spikes/cef-shell/`. Define una
ventana Win32, una barra de direcciones, un visor CEF y controles de historial
y recarga. El adaptador invoca la validación Rust. Usa CEF 156.0.30 para Windows
x64 y el bootstrap oficial para conservar el sandbox.

El cliente oficial se abrió en Windows y mostró restricciones de sandbox de
renderizador. La compilación y la ejecución del cliente NORT se verifican
por separado. La CI Windows puede producir el paquete sin instalar herramientas
globales en el equipo local. Ver [ENGINE-SPIKE.md](ENGINE-SPIKE.md) para
resultados, pruebas pendientes y reproducción.

La persistencia, las mediciones de rendimiento, el instalador y el análisis de
disponibilidad de la marca siguen pendientes.
