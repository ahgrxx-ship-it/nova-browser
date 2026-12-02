<div align="center">

[English](#english) · [Español](#espanol)

# N O R T

### More speed. Less waste.

**Built for a smoother Windows experience.**

[**↓ Download Windows preview**](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444581/artifacts/15438924224) · [Releases](https://github.com/ahgrxx-ship-it/nova-browser/releases) · [Performance](#performance)

Windows x64 · Chromium + Rust · Experimental preview

</div>

---

## English

### A browser that leaves room for everything else.

NORT is a Windows-first browser built around a simple idea: keep browsing responsive without wasting resources. Chromium powers the web; Rust coordinates native browser policies and resource management.

<a id="performance"></a>

### Real-world preview

![ChatGPT browsing snapshot: NORT 521 MB, Chrome 1,580.8 MB](docs/img/chatgpt-preview-en.svg)

December 2, 2026 — ChatGPT open in both browsers on the same PC. NORT was observed using 67% less Task Manager memory in this single snapshot. Browser profiles, pages and process counts differ; CPU readings are instantaneous. Build identity was not recorded. This is a compatibility observation, not a controlled benchmark.

### Performance, measured.

[![NORT and prepared Chrome: private committed memory for five loaded synthetic pages](docs/img/performance-en.svg)](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/BENCHMARKS-013.md)

| **166.9 MiB** | **492 ms** | **76 ms** |
| :---: | :---: | :---: |
| Private committed memory | First synthetic page request | On-demand tab activation |

Preview 1, median of three synthetic trials: one loaded page and 49 deferred tabs, with warm system caches. These figures are not a fully loaded 50-tab benchmark. [Full results and methodology](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/BENCHMARKS-BETA.md).

### Designed around you

| Feature | Experience |
| :--- | :--- |
| **Feather Engine** | Restore the active tab first. Keep other tabs ready to load when needed. |
| **Native Windows experience** | Responsive controls, independent profiles and local search suggestions. |
| **Liquid** · in development | Floating controls, monochrome themes and customizable home. |
| **Connected** · experimental | Chrome Runtime compatibility research. Google sign-in and extensions remain under validation. |

### Get NORT

[**↓ Download experimental Windows package**](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444581/artifacts/15438924224)

| Installer | Portable |
| :---: | :---: |
| `NORT-Setup-x64.exe` | `NORT-Portable-x64.zip` |
| Included in package | Included in package |

Extract the download. For portable use, extract its entire ZIP and run `NORT.exe` alongside the bundled Chromium files.

[Releases](https://github.com/ahgrxx-ship-it/nova-browser/releases) · [Builds](https://github.com/ahgrxx-ship-it/nova-browser/actions/workflows/cef-prototype.yml) · [Verification guide](docs/DESCARGAS.md)

Private unsigned Preview 5, with a known persistent-profile restart failure. Use a test profile, not sensitive browsing. GitHub access required; artifact expires December 4, 2026 at 00:51 UTC. Individual release assets are not published yet.

---

<a id="espanol"></a>

## Español

### Un navegador que deja espacio para todo lo demás.

NORT nace con una idea sencilla: navegar con fluidez sin desperdiciar recursos. Chromium impulsa la web y Rust coordina la gestión de recursos y las políticas propias del navegador.

### NORT en uso real

![ChatGPT abierto: NORT 521 MB, Chrome 1.580,8 MB](docs/img/chatgpt-preview-es.svg)

2 de diciembre de 2026 — ChatGPT abierto en ambos navegadores en el mismo equipo. NORT mostró un 67 % menos de memoria en esta captura puntual del Administrador de tareas. Los perfiles, páginas y procesos difieren; la CPU es una lectura instantánea. No se registró la compilación exacta. Es una observación de compatibilidad, no una prueba controlada.

### Rendimiento con datos reales

[![Comparación de memoria privada de NORT y Chrome preparado](docs/img/performance-es.svg)](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/BENCHMARKS-013.md)

| **166,9 MiB** | **492 ms** | **76 ms** |
| :---: | :---: | :---: |
| Compromiso privado | Primera petición sintética | Activación de pestaña bajo demanda |

Preview 1, mediana de tres pruebas sintéticas con una página cargada y 49 pendientes, y cachés del sistema disponibles. No equivale a 50 pestañas cargadas. [Resultados completos y metodología](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/BENCHMARKS-BETA.md).

### Diseñado para ti

| Función | Experiencia |
| :--- | :--- |
| **Feather Engine** | Restaura primero la pestaña activa y carga las demás bajo demanda. |
| **Windows nativo** | Controles propios, perfiles independientes y sugerencias locales. |
| **Liquid** · en desarrollo | Controles flotantes, temas monocromáticos e inicio personalizable. |
| **Connected** · experimental | Investigación de compatibilidad con Chrome Runtime; Google y extensiones en validación. |

### Descargar NORT

[**↓ Descargar paquete experimental para Windows**](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444581/artifacts/15438924224)

| Instalador | Portable |
| :---: | :---: |
| `NORT-Setup-x64.exe` | `NORT-Portable-x64.zip` |
| Incluido en el paquete | Incluido en el paquete |

Extrae la descarga. Para la edición portable, descomprime el ZIP completo y abre `NORT.exe` junto a sus archivos de Chromium.

[Versiones](https://github.com/ahgrxx-ship-it/nova-browser/releases) · [Compilaciones](https://github.com/ahgrxx-ship-it/nova-browser/actions/workflows/cef-prototype.yml) · [Verificar descarga](docs/DESCARGAS.md)

Preview 5 privada y sin firma, con fallo conocido al reabrir perfiles persistentes. Usa un perfil de prueba y evita la navegación sensible. Requiere acceso a GitHub; caduca el 4 de diciembre de 2026 a las 01:51 CET. Las descargas individuales todavía no están publicadas.

---

<div align="center">

[CORE-X](https://github.com/ahgrxx-ship-it/nova-browser/pull/18) · [Architecture](ARCHITECTURE.md) · [Security](SECURITY.md) · [Roadmap](ROADMAP.md)

**NORT — More speed. Less waste.**

</div>
