# MONOCHROME SPACES

Sistema visual común para todas las superficies internas de NORT: historial,
favoritos, privacidad, descargas, perfiles, ajustes, Feather, importación y el
panel de mandos.

La dirección es blanco perla, plata, gris humo, grafito y negro obsidiana. Sin
color de marca: **el acento es la propia tinta**. La jerarquía la llevan el
espacio, el tamaño de letra y un único trazo de selección, no el color.

Fuente de verdad: [`spikes/cef-shell/src/monochrome_tokens.h`](spikes/cef-shell/src/monochrome_tokens.h)
(valores) y [`spikes/cef-shell/src/monochrome.h`](spikes/cef-shell/src/monochrome.h)
(componentes). El tema de diálogo compartido
([`slate_dialog.h`](spikes/cef-shell/src/slate_dialog.h)) dibuja desde ahí, así que
no existe una segunda paleta.

## Paletas

| Rol | Pearl (claro) | Obsidian (oscuro) |
| --- | --- | --- |
| Canvas | `#F6F6F4` | `#0A0A0B` |
| Surface | `#FFFFFF` | `#111112` |
| Raised | `#FBFBFA` | `#17171A` |
| Sunken | `#EFEFEC` | `#0D0D0F` |
| Smoke | `#DCDCD6` | `#2A2A2E` |
| Line | `#E6E6E1` | `#26262A` |
| Ink | `#141416` | `#F4F4F2` |
| InkSoft | `#5A5A5F` | `#A8A8AC` |
| InkMuted | `#6C6C72` | `#8C8C92` |
| Accent | `#1C1C1F` | `#D8D8D6` |
| OnAccent | `#FAFAF8` | `#0B0B0C` |
| Selected | `#E7E7E2` | `#232327` |
| Success / Warn / Danger | `#3D6B52` / `#7A5A28` / `#8C3033` | `#8EBA9E` / `#C4A876` / `#D68A8C` |

Los tonos semánticos son apagados: un permiso bloqueado se lee, no alarma. Cada
tono lleva siempre una palabra («Allow», «Block», «Ask»); el color nunca
comunica solo.

`mono::Resolve()` elige el esquema con la preferencia de Windows
(`AppsUseLightTheme`). `NORT_MONO=light|dark` fija uno para revisión. El
contraste alto de Windows gana siempre: los controles usan los colores del
sistema y el acento desaparece.

## Espacio, radio y tipografía

- Escala: **4, 8, 12, 16, 24, 32** px lógicos. Todo múltiplo de 4.
- Radios: fila 8, tarjeta 12, panel 16, píldora completa.
- Filas: 40 simple, 54 doble línea, 30 cabecera de grupo.
- Tipografía: Display 26 semibold, Título 17 semibold, Cuerpo 13, Leyenda 11
  medium, Mono 12 (`Cascadia Mono`, reserva `Consolas`). Familia
  `Segoe UI Variable` con reserva de sistema.
- Todo se mide en píxeles lógicos y se escala con `MulDiv(..., dpi, 96)`.

## Componentes

| Componente | Regla |
| --- | --- |
| `SectionHeader` | Etiqueta en mayúsculas, `InkMuted`, con contador opcional a la derecha. Agrupa; no decora. |
| `Card` | Superficie con hairline y radio 12. Solo para resúmenes, estados vacíos y grupos. |
| `ListRow` | Dos líneas, monograma opcional, insignia a la derecha, raíl de 3 px al seleccionar, foco independiente del hover. |
| `Badge` | Píldora con tono + palabra. Se mide antes de dibujar para que el texto no la pise. |
| `EmptyState` | Marca discreta, título y una frase que dice qué aparecerá. Nunca un icono enorme. |
| `FocusRing` | Contorno redondeado propio, visible sobre cualquier superficie. |
| `Progress` | Barra determinada a partir de bytes reales. Sin temporizadores. |
| `Divider` | Hairline de 1 px; separa bloques, no filas. |

Los botones tienen dos niveles: **primario** (tinta sólida, uno por vista) y
**secundario** (hairline sobre canvas). Deshabilitado es tinta apagada, sin
borde.

## Movimiento

`mono::Fade()` funde un panel al aparecer (120 ms) y al cerrarse (90 ms), y solo
si `SPI_GETCLIENTAREAANIMATION` lo permite y no hay contraste alto. No hay
animaciones permanentes, ni temporizadores de adorno, ni transiciones que
retrasen una acción.

## Accesibilidad

- Contraste mínimo AA verificado por `monochrome_tokens`: tinta ≥ 7:1, texto
  secundario ≥ 4,5:1, insignias ≥ 4,5:1, hairline visible y < 1,6:1.
- Foco visible en todas las filas y botones; el orden de tabulación es el del
  recurso de diálogo.
- Los nombres accesibles de las listas se construyen con título, detalle y fecha
  (`LB_ADDSTRING`), no con el dibujo.
- Ninguna información depende solo del color: selección = raíl + fondo, estado =
  palabra + tono.
- En contraste alto se usan los colores y el resaltado del sistema.

## Cómo se aplica

1. Un diálogo incluye `slate_dialog.h` y crea un `slate::Theme` en
   `WM_INITDIALOG` (`theme.Init(hwnd, heading_id)`).
2. Se responde a `WM_CTLCOLOR*` con `theme.Colors(...)`, a `WM_DRAWITEM` con
   `theme.Button(...)` / `mono::ListRow(...)` y a `WM_MEASUREITEM` con las
   alturas de `mono::Row_`.
3. En `WM_SETTINGCHANGE` se vuelve a llamar a `theme.Init(...)` para cambiar de
   esquema sin reiniciar.
4. Ningún archivo declara colores propios. Si falta un rol, se añade al token,
   no al panel.

## Prueba reproducible

```bash
cd spikes/cef-shell
g++ -std=c++20 -O2 -Wall -Wextra -I src tests/monochrome_tokens_test.cpp -o /tmp/mono && /tmp/mono
```

También corre como CTest `monochrome_tokens`. Comprueba 33 pares y reglas; falla
si un token baja de AA, si un esquema se invierte o si el acento vuelve a tener
tono.

## Demostración visual

[`spikes/cef-shell/docs/monochrome/preview.html`](spikes/cef-shell/docs/monochrome/preview.html)
dibuja los componentes y las cinco superficies con estos mismos valores. Es una
prueba de diseño, **no** una captura del navegador en ejecución.

## Densidad, estados y movimiento

La densidad es deliberadamente compacta: fila de lista de 48 px (monograma de
32 px, título y detalle), cabecera de grupo de 26 px, fila de descarga de 52 px y
fila de permiso de 26 px. Nada baja de 40 px de alto interactivo.

Estados, en este orden:

1. **Carga**: filas esqueleto de la altura real de una fila, dibujadas con dos
   bloques (`smoke` al 45 % y al 25 % sobre `surface`). Sin animación. El texto
   de estado sigue anunciando «Reading…» para lectores de pantalla.
2. **Vacío**: tarjeta con título, una frase y la acción siguiente. Nunca una
   línea gris suelta.
3. **Error**: una sola línea de estado en `Danger`, con la causa y el siguiente
   paso; no se apila con otro mensaje.

Reglas de movimiento: sin timers ni animaciones de CPU. El hover, la pulsación y
el fundido existente (`mono::Fade`) son los únicos cambios animados; duración
200–250 ms cuando la haya. Cualquier movimiento decorativo debe poder
desactivarse sin perder información.

Las barras de desplazamiento no se dibujan a mano: en esquema oscuro se aplica
`DarkMode_Explorer` a listas y campos, y el sistema decide grosor y contraste.

## Nocturne (M0086.2)

La pasada extrema elige una dirección entre tres propuestas comparadas
(`spikes/cef-shell/docs/monochrome/proposals/`): **Nocturne** gana por profundidad
sin desenfoque por tarjeta, fidelidad alcanzable en GDI y coste bajo. Inkglass
dependía de `backdrop-filter` por tarjeta, que un diálogo Win32 no puede permitirse
sin composición propia; Quartz era el más barato pero renunciaba a la profundidad
que pide esta misión.

Receta del material, idéntica en Pearl y Obsidian (los tokens no cambian):

1. **Cuerpo**: rampa vertical en bandas (24 en tarjetas, 12 en fila
   seleccionada/hover) de `surface/raised` a `surface`. Sin DIB intermedio.
2. **Borde**: 1 px `line`; en la fila en reposo el borde es del color del cuerpo,
   para no dibujar una caja por fila.
3. **Luz de canto**: 1 px en el borde superior, desvanecido en los extremos
   (`TopLight`). Es lo que separa una tarjeta de un rectángulo.
4. **Elevación**: dos anillos de sombra muy mezclados con el canvas, solo debajo.
   No hay sombra difusa real ni bitmap cacheado.
5. **Selección**: rampa `selected` + borde + carril de tinta de 3 px. Encima,
   `TopLight`; nunca solo color.
6. **Iconos**: set vectorial propio de 13 glifos en una rejilla de 24, trazo
   1,4 px, dibujado con `LineTo`/`Ellipse`/`Polyline`. Sin fuente de iconos, sin
   atlas, sin DLL.
7. **Botón primario**: rampa de tinta (o plata en Obsidian), canto claro y radio
   11. Secundario: rampa `raised→surface`.
8. **Ventana**: esquinas redondeadas y borde de color del tema vía DWM; el
   material de ventana sigue siendo Mica (`liquid::ApplyMainWindow`).

Movimiento: sin timers nuevos. Hover y selección cambian en el mismo mensaje;
`mono::Fade` sigue siendo el único fundido y respeta `SPI_GETCLIENTAREAANIMATION`.

### Alternativas evaluadas

| Técnica | Veredicto |
| --- | --- |
| GDI + bandas (elegida) | Coste mínimo, sin superficies extra, idéntico en RDP y alto contraste (allí se usa el camino sólido del sistema). |
| Direct2D por tarjeta | Ya existe D2D en `liquid_paint` para el chrome; crear un target por tarjeta añade memoria y estados de dispositivo sin mejorar la luz de canto. |
| DirectComposition + acrylic por tarjeta | Efecto real de desenfoque, pero exige una composición propia, más superficie y más batería; además rompe el fallback sólido. Se reserva para el material de ventana. |
| Bitmap cacheado por tarjeta | Rápido de pintar pero multiplica memoria con DPI y tema; se descarta. |

### Presupuesto

Una fila en reposo son 2 llamadas de rectángulo; una seleccionada, 12 bandas +
1 línea + 1 contorno. Una tarjeta, 24 bandas y 2 anillos. Ninguna ruta asigna
bitmaps, crea hilos ni arranca temporizadores.
