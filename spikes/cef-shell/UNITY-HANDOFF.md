# UNITY — handoff

## Estado para el integrador

- Rama: `mission-050/project-unity`, HEAD de integración tras este bloque.
- Base verificable en Linux: Rust 29/29 raíz, 55/55 policy, C++ puro y guards.
- **No hay build Windows de este candidato.** No existe binario, paquete ni
  SHA256 que publicar todavía.
- Conservar `mission-044/project-leviathan` como referencia de la UI/Home.

## Pasos exactos

1. Clonar/actualizar y hacer checkout de `mission-050/project-unity`.
2. Configurar MSVC x64, CMake y `CEF_ROOT` del binario fijado (CEF/Chromium 156).
3. `cd spikes/cef-shell && ./build.ps1 -BuildRoot <dir> ...`.
4. `ctest --test-dir <build> -C Release --output-on-failure`.
5. Ejecutar Sentinel P0/P1 y smoke con perfil sintético:
   `python tests/sentinel/run_all.py` (leer args; no usar perfiles reales).
6. Verificar manualmente: Home (buscador, accesos, wallpaper), menú completo,
   Ctrl+K, pestañas/grupos/espacios, zoom, maximizar/Snap/F11/DPI, cierre sin
   procesos propios.
7. Solo si todo pasa: empaquetar, calcular SHA256 y actualizar el único
   `NORT Browser.lnk` a la compilación verificada. No borrar builds/perfiles.

## Tareas de código prioritarias antes de una beta

1. **Privacidad/Recovery/Maintenance**: añadir operaciones a
   `browser_data.{h,cpp}`, panel de permisos por sitio y botón de copia/
   restauración; probar con datos sintéticos.
2. **Feather PID**: cachear `(pid, creation_time)` en `feather_engine.cpp`.
3. **Zoom por sitio** y atajos globales con foco en chrome.
4. **Command Center**: historial/favoritos con consultas asíncronas acotadas.
5. **Grupos plegables**: tira por identificadores.

## Qué no hacer

- No fusionar ramas completas de Sentinel/Phantom/Fortress: reintroducen la
  sidebar eliminada.
- No declarar verificado Home/menú sin ejecutar el binario.
- No publicar contadores de Shield ni benchmarks no medidos.
- No tocar `main`, no force push, no modificar ramas ajenas.
- No subir perfiles, cookies, tokens ni rutas personales.

## Evidencia adjunta

- `UNITY-INVENTORY.md`, `UNITY-ARCHITECTURE.md`, `UNITY-FEATURES.md`,
  `UNITY-BENCHMARKS.md`, `UNITY-BACKLOG.md`, `UNITY-STATUS.md`.
- `SENTINEL-STATUS.md`, `PHANTOM-HANDOFF.md`, `FORTRESS-HANDOFF.md`,
  `CHROMIUM-NEXUS-MATRIX.md` (documentos de los agentes, sin reescribir).
- Hashes de Phantom pertenecen a su build, no a este candidato.
