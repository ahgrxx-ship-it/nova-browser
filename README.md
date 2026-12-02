<div align="center">

[English](#english) · [Español](#espanol)

# N O R T

### More speed. Less waste.

A Windows-first browser. Built for a lighter everyday experience.

**[↓ Download for Windows](#download)** · [Releases](https://github.com/ahgrxx-ship-it/nova-browser/releases)

Windows x64 · Chromium · Rust · Private preview

</div>

---

<a id="english"></a>

## English

NORT brings a native Windows interface together with Chromium and Rust-based resource management. Designed for everyday browsing, especially on modest hardware.

**Less clutter. More room for what matters.**

| | |
| :--- | :--- |
| **Feather Engine** | Adaptive resource policies and progressive session restoration. |
| **Native experience** | Windows controls, local profiles, tabs and an address bar with local suggestions. |
| **Everyday essentials** | Bookmarks, history and downloads. |

<a id="download"></a>

### Download

**[↓ Download Windows x64 preview](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444581/artifacts/15438924224)**

| Edition | Inside the download |
| :--- | :--- |
| Installer | `NORT-Setup-x64.exe` |
| Portable | `NORT-Portable-x64.zip` |

Extract the downloaded archive, then choose the installer or extract the entire portable package and launch `NORT.exe`. The executable requires its accompanying Chromium files.

Private, unsigned experimental Preview 5 (commit `68e317c`); persistent-profile restart has a known test failure. Use a separate test profile, not sensitive browsing. GitHub sign-in with repository access is required. The artifact expires December 4, 2026 at 00:51 UTC.

[All builds](https://github.com/ahgrxx-ship-it/nova-browser/actions/workflows/cef-prototype.yml) · [Release channel](https://github.com/ahgrxx-ship-it/nova-browser/releases) · [Download verification](docs/DESCARGAS.md)

Individual release assets are not published yet.

### What's next

- **Liquid Titan:** floating interface, monochrome themes and customization; visual fixes in progress.
- **CORE-X:** Rust performance research, diagnostics and security improvements; integration pending.
- **Connected:** experimental Chrome Runtime compatibility; Google sign-in and extension persistence still under validation.

![NORT Browser — Feather Engine, historical 0.12 preview](docs/img/feather-nort-012.jpg)

*Historical preview. Liquid Titan is still in development.*

---

<a id="espanol"></a>

## Español

NORT combina una interfaz nativa de Windows con Chromium y gestión de recursos en Rust. Diseñado para una navegación cotidiana más ligera, especialmente en equipos modestos.

**Menos distracciones. Más espacio para lo importante.**

| | |
| :--- | :--- |
| **Feather Engine** | Gestión adaptativa de recursos y restauración progresiva de sesiones. |
| **Experiencia nativa** | Controles de Windows, perfiles locales, pestañas y sugerencias de búsqueda. |
| **Lo esencial** | Favoritos, historial y descargas. |

### Descargas

**[↓ Descargar vista previa para Windows x64](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444581/artifacts/15438924224)**

| Edición | Incluida en la descarga |
| :--- | :--- |
| Instalador | `NORT-Setup-x64.exe` |
| Portable | `NORT-Portable-x64.zip` |

Extrae el archivo descargado y elige el instalador o descomprime el paquete portable completo y abre `NORT.exe`. El ejecutable necesita los archivos de Chromium incluidos.

Preview 5 experimental privada, sin firma (commit `68e317c`), con un fallo conocido de reapertura de perfil persistente. Usa un perfil de prueba y evita la navegación sensible. Requiere acceso al repositorio. El artefacto caduca el 4 de diciembre de 2026 a las 01:51 CET.

[Compilaciones](https://github.com/ahgrxx-ship-it/nova-browser/actions/workflows/cef-prototype.yml) · [Canal de versiones](https://github.com/ahgrxx-ship-it/nova-browser/releases) · [Verificar descarga](docs/DESCARGAS.md)

Las descargas individuales de Releases todavía no están publicadas.

### Próximas novedades

- **Liquid Titan:** interfaz flotante, temas monocromáticos y personalización; errores visuales en corrección.
- **CORE-X:** investigación de rendimiento en Rust, diagnóstico y seguridad; integración pendiente.
- **Connected:** compatibilidad experimental con Chrome Runtime; acceso a Google y persistencia de extensiones en validación.

---

<div align="center">

[Liquid Titan](https://github.com/ahgrxx-ship-it/nova-browser/tree/mission-018/liquid-ui-opencode) · [CORE-X](https://github.com/ahgrxx-ship-it/nova-browser/pull/18) · [Connected](https://github.com/ahgrxx-ship-it/nova-browser/pull/16)

[Architecture](ARCHITECTURE.md) · [Security](SECURITY.md) · [Benchmarks](BENCHMARKS.md) · [Roadmap](ROADMAP.md)

**NORT — More speed. Less waste.**

</div>
