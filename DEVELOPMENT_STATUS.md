# Estado de desarrollo de NORT Browser

Actualizado el 17 de noviembre de 2026.

La [PR #3](https://github.com/ahgrxx-ship-it/nova-browser/pull/3) pasó CI y se
integró en `main` mediante `2e5df2d`. Sus commits ya contenían la PR #1.
Se conservan la base Rust 0.2.0, el informe de OpenCode y el nombre del
repositorio privado `nova-browser`.

La [PR #4](https://github.com/ahgrxx-ship-it/nova-browser/pull/4) contiene
un prototipo aislado en `spikes/cef-shell/`. El cliente NORT construido en
GitHub Actions abrió Example Domain en Windows 11 x64. También pasó la
navegación desde la barra y las pruebas de Atrás, Adelante y Recargar.
Pasaron formato, compilación y las 21 pruebas unitarias Rust.

El sandbox de renderizadores y la separación efectiva del iframe entre
sitios quedaron comprobados. El diagnóstico mostró el servicio de red
como `Not Sandboxed` y el cierre dejó el directorio del perfil temporal
aunque todos los procesos terminaron. Ver [ENGINE-SPIKE.md](ENGINE-SPIKE.md)
para la evidencia y las instrucciones de reproducción.

Antes de ampliar la compatibilidad, investigar la limpieza del perfil
temporal y evaluar la política del sandbox del servicio de red. Después,
continuar con las mediciones y las puertas de seguridad de ADR-0001.
