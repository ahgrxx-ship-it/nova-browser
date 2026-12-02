<div align="center">

# N O R T

**More speed. Less waste.**

Un navegador experimental para Windows, diseñado para aprovechar mejor los recursos de tu PC.

[**↓ Descargar NORT para Windows**](#descargas) · [Novedades](#novedades) · [Desarrollo](#desarrollo)

Windows x64 · Chromium + Rust · Vista previa privada

</div>

## Descargas

[**↓ Descargar paquete Windows x64**](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444581/artifacts/15438924224)

El paquete experimental Preview 5 contiene las dos ediciones. Descárgalo y extrae el ZIP exterior.

| Edición | Archivo | Cómo usarla |
| :--- | :--- | :--- |
| Instalador | `NORT-Setup-x64.exe` | Instala NORT en Windows. |
| Portable | `NORT-Portable-x64.zip` | Extrae la carpeta completa, sin instalación. |
| Ejecutable | `NORT.exe` | Abre NORT desde la carpeta portable extraída; necesita sus archivos de Chromium. |

**Descargas individuales:** pendientes de publicación en [GitHub Releases](https://github.com/ahgrxx-ship-it/nova-browser/releases).

Requiere acceso a este repositorio privado. El candidato no está firmado y presenta un fallo conocido de reapertura de perfil persistente. El artefacto caduca el 4 de diciembre de 2026. Usa un perfil experimental y consulta la [guía de descarga y verificación](docs/DESCARGAS.md). [Compilaciones disponibles](https://github.com/ahgrxx-ship-it/nova-browser/actions/workflows/cef-prototype.yml).

## Una navegación con menos distracciones

- **Esencial:** pestañas, favoritos, historial, descargas y búsqueda.
- **Feather:** gestión adaptativa de recursos y restauración progresiva de pestañas.
- **Privacidad:** perfiles independientes y protecciones de Chromium.
- **Nativo:** interfaz Windows y políticas de navegación escritas en Rust.

![NORT Browser — captura histórica del panel Feather](docs/img/feather-nort-012.jpg)

*Captura de NORT 0.12. La nueva interfaz Liquid está en desarrollo.*

## Novedades

| Proyecto | Qué estamos preparando |
| :--- | :--- |
| [Liquid / Titan](https://github.com/ahgrxx-ship-it/nova-browser/tree/mission-018/liquid-ui-opencode) | Interfaz monocromática, componentes flotantes, temas y personalización. Aún presenta regresiones visuales. |
| [CORE-X](https://github.com/ahgrxx-ship-it/nova-browser/pull/18) | Herramientas de diagnóstico, experimentos de rendimiento en Rust y actualización de SQLite. Pendiente de integración y validación completa. |
| [Feather / Connected](https://github.com/ahgrxx-ship-it/nova-browser/pull/16) | Gestión de recursos y compatibilidad experimental con Chrome Runtime. Google y extensiones aún en validación. |

## Desarrollo

NORT sigue en fase experimental privada. No es una beta estable ni una distribución pública.

[Arquitectura](ARCHITECTURE.md) · [Seguridad](SECURITY.md) · [Benchmarks](BENCHMARKS.md) · [Hoja de ruta](ROADMAP.md) · [Estado](DEVELOPMENT_STATUS.md)

<div align="center">

**NORT — More speed. Less waste.**

</div>
