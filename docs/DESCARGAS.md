# Descargas y pruebas de NORT en Windows

**Canal privado experimental.** Requiere Windows 10/11 x64 y una cuenta de GitHub con acceso a este repositorio. Usa un perfil de prueba y datos sintéticos. Los instaladores son sin firma Authenticode. Si Windows bloquea la ejecución, detén la prueba. Para compilar la aplicación desde el código, se requieren PowerShell 7, CMake, Visual Studio 2022 con C++ de escritorio y el SDK de Windows, y Rust con destino `x86_64-pc-windows-msvc`. [Instrucciones de compilación](https://github.com/ahgrxx-ship-it/nova-browser/blob/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb/spikes/cef-shell/README.md#build-and-run-on-windows-x64).

## Candidatos disponibles el 1 de diciembre de 2026

| Candidato | Origen confirmado en Actions | Vencimiento en hora peninsular |
| --- | --- | --- |
| [Preview 5 · Windows x64](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444581/artifacts/15438924224) | [`68e317c`](https://github.com/ahgrxx-ship-it/nova-browser/commit/68e317c149ef8ff394287e0bd8e89731e6fe6b77) · [Ejecución Windows](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444581) | 4 de diciembre, 01:51 CET |
| [Preview 5 · compilación CI con código Connected](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46566036046/artifacts/15449640027) | [`bc09c6d`](https://github.com/ahgrxx-ship-it/nova-browser/commit/bc09c6d6ea65d82a21b8727706ca7ffecb4bf5cb) · [Ejecución Windows](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46566036046) | 4 de diciembre, 04:24 CET |

Los dos artefactos tienen el mismo nombre visible, `NORT-0.20.0-preview.5-windows-x64-candidate`. Comprueba **el ID de ejecución y el commit** antes de descargar. El digest SHA-256 que devuelve GitHub identifica el ZIP exterior de cada artefacto. Para `15438924224` es `2d0f006ba028010c0b863994358b9e4a137df7f28b4bdc2b9839af9c128e1162` y para `15449640027` es `a030bac2d994e5fc94ee976da4bed8f15b3b6bfda395fe71480a86a000a9e0f7`.

[GitHub Releases](https://github.com/ahgrxx-ship-it/nova-browser/releases) estaba vacío al revisar. Una vez vencido un enlace, abre [Actions · Windows CEF prototype](https://github.com/ahgrxx-ship-it/nova-browser/actions/workflows/cef-prototype.yml?query=branch%3Amission-014%2Fproject-beta), elige una ejecución, comprueba su commit y busca el paquete Windows en **Artifacts**. Un resultado fallido puede incluir un candidato porque la subida se ejecuta tras generar los paquetes. Los artefactos de diagnóstico se conservan un día. La distribución Windows se conserva tres días.

## Instalar o ejecutar la versión portable

1. Descarga el artefacto Windows y extrae su ZIP exterior. Lee el `README.txt` incluido.
2. En la carpeta extraída, calcula el hash de ambos paquetes y compáralo con `SHA256SUMS.txt`.

   ```powershell
   Get-Content .\SHA256SUMS.txt
   Get-FileHash -Algorithm SHA256 -LiteralPath .\NORT-Setup-x64.exe, .\NORT-Portable-x64.zip
   ```

3. Para la **edición portable**, extrae todo `NORT-Portable-x64.zip` en una carpeta propia y mantén juntos los archivos, incluido `NORT.portable`. Abre `NORT.exe` si la política del equipo permite la ejecución. Para la **edición instalada**, abre `NORT-Setup-x64.exe` con la misma condición.
4. Si necesitas repetir una prueba, recuerda que ambas ediciones conservan datos en el equipo. La portable usa `%LOCALAPPDATA%\NORT Portable` y la instalada `%LOCALAPPDATA%\NORT Browser`.

El hash verifica la integridad del archivo. La confianza en el origen depende además de descargarlo desde el repositorio y comprobar el commit y la ejecución.

## Qué pasó en CI

- **main, `2e5df2d`.** [CI Rust de la base](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/44037581111) aprobado. En ese commit solo existe el workflow Rust.
- **`68e317c`.** [Rust aprobado](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46546444586). Windows pasó compilación, pruebas Rust del puente, HTTPS y limpieza temporal, restauración progresiva y en cola, páginas de error HTTP, descarga manual de pestañas y recuperación, bienvenida, descargas y prueba de distribución. Falló la reapertura del perfil persistente al esperar `Fixture retained` y observar Home. Se omitió la recuperación del instalador 0.12 y su actualización quedó fuera de esa prueba. La subida del paquete candidato sí pasó.
- **`bc09c6d`.** [Rust aprobado](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46566036079). Windows pasó las pruebas Rust del puente, la compilación, el empaquetado y la subida. Fallaron HTTPS/cierre/limpieza temporal, restauración progresiva y en cola, restauración de errores HTTP, descarga manual de pestañas, bienvenida, descargas y la prueba de distribución. La prueba de perfil persistente se omitió en esta ejecución. Los registros muestran que la prueba inicial y la de distribución esperaban `NORT Home` y observaron otro estado. Esto no establece la causa de los fallos.
- **`19a758a` (histórico).** [Windows](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46326957619) falló en la reapertura persistente y en el segundo ciclo instalado. En ese momento también fallaron las dos subidas por cuota. Los uploads de los dos candidatos de la tabla son posteriores y sí completaron.

## Connected creado localmente

La compilación local M016 identifica `bc09c6d` como su respaldo de código en GitHub. Se verificaron los SHA-256 del instalador local `NORT-Connected-Setup-x64.exe` y del ZIP local `NORT-Connected-Portable-x64.zip` frente a su propio manifiesto. El instalador local figura sin firma. Los paquetes locales y los de Actions tienen rutas de producción distintas y su equivalencia binaria está sin comprobar.

El registro local declara 34 pruebas Rust y tres nativas aprobadas. La revisión automática bloqueó el lanzamiento aislado. Instalación, actualización, ventanas emergentes, autenticación de Google y persistencia de extensiones siguen pendientes de validación de esa compilación. El gestor completo de contraseñas, el autocompletado y Sync siguen pendientes. Consulta la [PR #16](https://github.com/ahgrxx-ship-it/nova-browser/pull/16) para el trabajo posterior.
