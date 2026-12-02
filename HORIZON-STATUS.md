# HORIZON-STATUS — Misión 029

Actualizado el 2 de diciembre de 2026. Rama `mission-029/horizon`.

## Base y alcance

- Base local: `main` en `2b32bac`. La rama `mission-021-024/project-ascension`
  no es accesible desde este host (solo `main` está expuesta), así que la
  misión parte del scaffold Rust 0.2.0 validado.
- Este chat trabaja en su propio directorio (`NORT-Horizon`, worktree aislado);
  `main` y las carpetas de otros agentes no se tocan.
- El repositorio **no tenía ninguna de las funciones pedidas**: no hay motor,
  GUI, ni sesión. Lo entregado es el núcleo lógico (política pura, sin FFI) que
  la interfaz y el adaptador CEF consumirán. No se declara un navegador
  funcional.

## Estado por función

| Función | Estado | Módulo |
| --- | --- | --- |
| Ctrl+F (buscar en página) | Núcleo completo: consulta validada, mayúsculas, palabra completa, siguiente/anterior con vuelta, recuento | `src/find` |
| Ctrl+Shift+T (reabrir pestaña) | Completo: historial de 25, restaura índice, grupo y pestaña activa | `src/tabs/collection.rs` |
| Pestañas fijadas | Completo: bloque fijado contiguo al frente, desfijar y mover respetan el bloque | `src/tabs/collection.rs` |
| Pestañas duplicadas | Completo: copia tras el origen, sin estado de audio/formulario | `src/tabs/collection.rs` |
| Pestañas agrupadas | Completo: crear/renombrar/colapsar/eliminar, color, nombre único; el grupo se limpia al quedar vacío | `src/tabs/collection.rs` |
| Búsqueda de pestañas | Completo: título, URL y grupo, sin distinguir mayúsculas, límite 50 | `src/tabs/collection.rs` |
| Silenciar e indicadores multimedia | Completo: indicador Ninguno/Sonando/Silenciada, contadores | `src/tabs/collection.rs` |
| Picture-in-Picture | Política y ventana flotante: vídeo en reproducción, gesto, DRM opcional, auto-PiP opcional, colocación y ajuste a pantalla | `src/media` |
| Espacios de trabajo | Completo: hasta 12, nombres únicos validados, cambio, traslado de pestaña entre espacios, último espacio protegido | `src/workspaces` |
| Vista dividida | Completo: orientación, proporción 20–80 %, mínimo 240 px por panel | `src/layout` |
| Impresión y guardado | Ajustes de impresión validados y nombre de archivo seguro (sin rutas, nombres reservados de Windows, control) | `src/commands` |
| Importar/exportar favoritos | Netscape HTML: carpetas anidadas, entidades, solo `http`/`https`, omite `javascript:`/`data:` | `src/bookmarks` |
| Selección de buscador | 5 motores HTTPS, plantilla con `{query}`, selección con reserva, alta/baja, resolución URL vs búsqueda | `src/search` |
| Ventanas emergentes y atajos | Presupuesto por navegación, gesto obligatorio, esquemas seguros; registro de atajos con conflictos, reservados y reasignación | `src/commands` |

Pendiente de interfaz/motor (no verificable en Linux/Cloud): barra de
direcciones real, menús, diálogos, integración CEF, foco/IME y capturas de PiP.

## Verificación

- `cargo fmt --check`, `cargo check --locked`, `cargo test --locked`: **81
  pruebas pasan**, 0 fallos (Rust 1.100.1, Linux x64).
- CI Windows añadida en `.github/workflows/windows.yml` (fmt, check, test en
  `windows-latest`, push a `main`, `mission-**` y pull requests).
- Sin resultados remotos de CI en esta sesión: el host no expone el estado de
  Actions. La compilación Windows queda a cargo de ese flujo.
- Límite real: el entorno Cloud no compila CEF/Chromium ni ejecuta una GUI
  Windows; no se afirma nada sobre integración nativa.

## Siguiente tarea

1. Consumir estos módulos desde el shell Win32 y el adaptador CEF (Mission 002
   sigue bloqueada por el entorno de compilación C++).
2. Conectar los comandos del registro a aceleradores reales y persistir
   espacios, grupos y atajos en SQLite (sin perfil en Git).
3. Añadir pruebas de integración del adaptador con un host simulado antes de
   la GUI.
