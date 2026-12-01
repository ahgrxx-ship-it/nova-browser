# NORT Browser

**Navegador experimental para Windows 10 y 11 de 64 bits.** NORT explora una navegación ágil en equipos con recursos modestos, con una interfaz nativa, un núcleo de políticas en Rust y el motor web Chromium a través de CEF.

[Descargar para Windows](#descargar-para-windows) · [Qué puedes probar](#qué-puedes-probar) · [Arquitectura](#arquitectura) · [Documentación](#documentación)

> **Vista previa privada, con la Beta bloqueada.** La rama `main` contiene la base Rust. El navegador con interfaz y motor web se desarrolla en la [PR #16](https://github.com/ahgrxx-ship-it/nova-browser/pull/16). La reapertura de perfiles persistentes y la validación de Connected siguen pendientes.

## Descargar para Windows

[**Descargar Preview 5 experimental · Windows x64**](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444581/artifacts/15438924224)

Este candidato del commit `68e317c` incluye instalador y versión portable sin firma. Pasó varias pruebas en Windows, incluida la prueba de distribución sin actualización desde 0.12. **Falló la prueba de reapertura de perfil persistente.** Descarga con una cuenta de GitHub que tenga acceso al repositorio. El artefacto caduca el **4 de diciembre de 2026**.

Para elegir entre instalador y portable, verificar SHA-256 o consultar el candidato Connected, abre la [guía de descarga y verificación](docs/DESCARGAS.md). Las [ejecuciones de Windows](https://github.com/ahgrxx-ship-it/nova-browser/actions/workflows/cef-prototype.yml?query=branch%3Amission-014%2Fproject-beta) permiten localizar artefactos posteriores cuando caduquen los enlaces.

## Qué puedes probar

| Función | Estado |
| --- | --- |
| Navegación, pestañas, favoritos, historial y descargas | Implementados en la vista previa. Consulta las pruebas de cada compilación antes de usarla. |
| Barra de direcciones | Distingue búsquedas de direcciones y ofrece sugerencias locales a partir de favoritos e historial. |
| Feather Engine | Restaura sesiones progresivamente y muestra métricas de los procesos de NORT. La estabilidad de la reapertura sigue en validación. |
| Connected Experimental | Implementa un perfil separado con Chrome Runtime, interfaz de extensiones, gestión de ventanas emergentes e importación revisada de favoritos. El inicio de sesión en Google y la ejecución y persistencia de extensiones siguen pendientes de validación. |
| Contraseñas, autocompletado y sincronización | Pendientes. Connected dispone de una base DPAPI probada con credenciales sintéticas. |

![Panel Feather de NORT 0.12 en Windows, con 20 pestañas y 19 pendientes de carga](docs/img/feather-nort-012.jpg)

*Captura histórica verificada de NORT 0.12, con una sesión de prueba de 20 pestañas. [Contexto y otras capturas](https://github.com/ahgrxx-ship-it/nova-browser/tree/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/docs/evidence/mission-012).*

## Arquitectura

| Componente | Responsabilidad |
| --- | --- |
| [Núcleo Rust](src) | Políticas de navegación, perfiles, pestañas y recursos. |
| [Puente Rust y SQLite](https://github.com/ahgrxx-ship-it/nova-browser/tree/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/spikes/cef-shell/policy) | Almacenamiento local, sesiones y lógica del prototipo expuesta a la aplicación nativa. |
| [Interfaz nativa Win32 y adaptador CEF](https://github.com/ahgrxx-ship-it/nova-browser/tree/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/spikes/cef-shell) | Ventana, controles, integración del motor y renderizado Chromium. |
| [Distribución Windows](https://github.com/ahgrxx-ship-it/nova-browser/tree/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/spikes/cef-shell/distribution) | Creación del instalador, paquete portable y sumas de comprobación. |

## Documentación

| Si quieres… | Consulta |
| --- | --- |
| Instalar o verificar un paquete | [Descargas y pruebas Windows](docs/DESCARGAS.md) |
| Compilar el prototipo en Windows | [Instrucciones CEF](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/spikes/cef-shell/README.md#build-and-run-on-windows-x64) |
| Entender el diseño y sus límites | [Arquitectura](ARCHITECTURE.md) · [Seguridad](SECURITY.md) · [Feather](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/FEATHER-ENGINE.md) |
| Seguir el estado de desarrollo | [Estado de main](DEVELOPMENT_STATUS.md) · [PR #16](https://github.com/ahgrxx-ship-it/nova-browser/pull/16) · [Plan Beta](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/BETA-MASTER-PLAN.md) |
| Investigar compatibilidad y rendimiento | [Matriz de compatibilidad](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/COMPATIBILITY-MATRIX.md) · [Protocolo de medición](BENCHMARKS.md) · [Resultados Beta](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/BENCHMARKS-BETA.md) |
| Revisar requisitos y próximos hitos | [Requisitos del producto](PRODUCT_REQUIREMENTS.md) · [Hoja de ruta](ROADMAP.md) |

Para comprobar el núcleo de `main` con Rust estable, ejecuta `cargo fmt --check`, `cargo check --locked` y `cargo test --locked`. Para compilar la aplicación, usa las instrucciones CEF desde el código del prototipo. El nombre histórico del repositorio privado es `nova-browser`.
