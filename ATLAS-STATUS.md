# ATLAS — checkpoint de integración

## Base recuperada

- Rama independiente `mission-028/atlas`, directorio `<Desktop>/NORT-Atlas`.
- Base Ascension `84e2650`. CORE-X `bfa70c9`, Liquid Titan `eb3c54e`
  y Connected `0ebb6f9` son antecesores comprobados con Git.
- PR #18 conserva CORE-X. PR #19 anuncia Eclipse, pero su SHA revisado
  sigue siendo `eb3c54e`, ya integrado en Ascension. No se atribuyen al
  ejecutable cambios anunciados únicamente en el texto de una PR.
- Proyecto original conserva sus cuatro archivos modificados, incluidos
  avances FFI y cambios visuales. Se recupera aquí únicamente el trabajador
  Rust y la selección exacta de ventana del smoke test para validarlos.
- Repositorio privado comprobado. `main` intacto.

## Bloque actual

- Backend nativo de comandos para Eclipse, sin puente JavaScript. Impresión
  usa CEF. Buscar, siguiente/anterior y guardar usan los comandos oficiales
  disponibles de Chrome Runtime con comprobación de capacidad. El backend
  de búsqueda explícita también admite Alloy.
- Atajos de contenido Ctrl+F/P/S y F3/Shift+F3. La disponibilidad visual en
  cada runtime todavía requiere prueba real.
- Enlaces respetan pestaña actual y apertura en segundo plano. Disposiciones
  privadas o no soportadas no se convierten en pestañas persistentes normales.
- Frontera storage recuperada usa tokens opacos registrados, propiedad de
  hilo y retirada previa al cierre. Validación focal en curso.

## Validación pendiente

Release MSVC independiente configurada con CEF binario local fijado, sin
descargar otro motor. Primera compilación y pruebas FFI en curso.

Siguiente paso exacto: terminar ambas ejecuciones, recompilar con los comandos
ATLAS, ejecutar CTest y smoke Alloy/Connected persistente. Resolver cualquier
fallo antes de empaquetar en `<Desktop>/NORT-Builds/M0028-Atlas`.

Google autenticado, Meet, ChatGPT, extensiones tras reinicio, instalación,
actualización y asociaciones Windows permanecen pendientes de validación.
Conservar el acceso directo actual hasta verificar el paquete nuevo.
