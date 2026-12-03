# NORT Home — propuesta aislada (M0091)

Propuesta de página de inicio para que la revise el integrador. **No está
conectada al arranque real**: `resources/new_tab.html`, `resources/home.js` y
`cef_host.cpp` pertenecen al trabajo de Agente 4 y este bloque no los toca.

Abrir `index.html` directamente o servirlo con cualquier servidor estático.

## Qué incluye

- **Buscador** único, con foco por `Ctrl/Cmd+K`, icono de envío y etiqueta
  accesible. El formulario no envía a ningún proveedor en esta propuesta.
- **Accesos rápidos** con glifo vectorial, estado hover y acción de añadir.
- **Favoritos visuales**: tarjeta con monograma, host y título a dos líneas.
- **Reloj opcional**, con fecha larga y saludo dependiente de la hora
  (`Good morning/afternoon/evening/night`).
- **Fondos**: plano, velo radial y rejilla; todos monocromos, sin fotografía.
- **Modo minimalista**: deja buscador, reloj y saludo; oculta accesos y
  favoritos.
- **Adaptación**: 1440, 1024, 768 y 430 px; una columna por debajo de 640.
- **Movimiento**: 160–180 ms en hover y dock; `prefers-reduced-motion` lo anula.
- Persistencia en `localStorage` solo de las preferencias de la propuesta
  (`nort-home-scheme`, `nort-home-bg`, `nort-home-clock`, `nort-home-greeting`,
  `nort-home-minimal`).

## Qué NO hace (a propósito)

- No guarda historial, favoritos ni telemetría.
- No usa imágenes remotas ni fuentes descargadas.
- No implementa el proveedor de búsqueda ni el diálogo de fondos del producto.
- No modifica el perfil ni el arranque.

## Contrato de integración

Si Agente 4/Abacus adopta la propuesta:

1. Mantener las claves de `localStorage` o migrarlas a la configuración del
   perfil; no duplicar estado en dos sitios.
2. Los accesos rápidos deben validar `http/https`, rechazar credenciales en la
   URL y limitar a 12 entradas (el `home.js` actual ya aplica reglas parecidas).
3. El reloj y el saludo se actualizan cada 15 s; no crear un timer por tarjeta.
4. El fondo personalizado, si se habilita, debe pasar por el mismo filtro de
   rutas que el resto del perfil y no salir del equipo.
5. Reutilizar los tokens de `src/monochrome_tokens.h`; no introducir una paleta
   nueva en el HTML del arranque.

Capturas: `captures/home-obsidian-1440.png`, `home-pearl-1440.png`,
`home-pearl-minimal.png`, `home-obsidian-768.png`.
