# NORT Monochrome 1.0

La brújula identifica el producto. El título de la pestaña, el origen visible y el perfil identifican el contexto en el que actúa la persona. El lema de Home sigue siendo «More speed. Less waste.».

Una sola rampa neutra, sin matiz: obsidiana, grafito, plata, perla.

| Uso | Color |
| --- | --- |
| Fondo | #0C0C0E |
| Superficie | #18181B |
| Elevado | #26262A |
| Selección | #303034 |
| Texto | #F5F5F5 |
| Texto secundario | #A7A7AB |
| Borde | #3A3A3E |
| Acento | #D6D6D8 (plata, nunca azul) |

## Componentes

En 0.11 la barra de pestañas ocupa 40 píxeles lógicos y la navegación 44.
Los controles de navegación conservan objetivos de 32 píxeles y el marco
de ventana nativo. El indicador de carga de cada pestaña cambia con los
eventos de CEF, sin temporizador de animación.

Los ajustes muestran General, Buscador, Descargas, Perfiles, Idioma y
Acerca de NORT. El selector de carpeta pertenece a Windows y el acceso
a aplicaciones predeterminadas abre su mecanismo oficial. Las páginas
web externas no reciben una API de configuración.

El panel de descargas se ancla bajo la barra y se limita al área de trabajo
del monitor. Comparte colores, tipografía, estados y botones de Slate
con los demás paneles.

- Alinear en unidades lógicas de 4 y 8. Recalcular geometría y fuentes al cambiar de DPI. Usar Segoe UI Variable con Segoe UI de reserva. Respetar los colores del sistema en alto contraste.
- Mantener un orden de foco predecible, un nombre accesible para cada icono y un indicador de foco independiente de hover. Combinar texto o forma con color para comunicar selección, carga y errores.
- Conservar minimizar, maximizar, arrastrar y redimensionar mediante el marco de Windows. Favorecer botones Win32 con dibujo propio donde interese conservar semántica de teclado. El repintado responde a cambios de estado.
- Para Home, servir HTML, CSS, JavaScript y brújula empaquetados. No cargar tipografías, imágenes ni bibliotecas externas al abrir la pestaña. Los accesos son enlaces, la búsqueda es un formulario y la personalización es un diálogo con foco.
- Reservar las operaciones del sistema de archivos y de perfiles para la interfaz nativa. Una página visitada no puede invocar esas operaciones mediante una API JavaScript.
- Usar textos concretos para esperas, errores y acciones irreversibles. Mantener la denominación del control en español e inglés. No usar un candado para sugerir que un sitio es fiable.

## Elección de tecnología

El prototipo ya usa controles Win32 y un renderizador CEF para el contenido. Reutilizar ambos permite conservar el foco, los atajos, el ciclo de vida y el modelo de procesos. Direct2D y DirectWrite serían candidatos si se identifican problemas medidos de escalado o composición que justifiquen incorporar otro camino de dibujo.

## Patrones de referencia

La separación entre controles frecuentes y acciones de desbordamiento informa la barra compacta de NORT. La gestión de pestañas debe seguir disponible con teclado. Una selección de perfil debe comunicar qué datos van a cambiar. [Firefox](https://support.mozilla.org/en-US/kb/customize-firefox-controls-buttons-and-toolbars) · [Chrome](https://support.google.com/chrome/answer/2391819) · [Edge](https://support.microsoft.com/en-us/edge/sign-in-and-create-multiple-profiles-in-microsoft-edge)

## Revisión visual

Comparar la misma pantalla antes y después con datos ficticios. Incluir ventana estrecha, maximizada, teclado, textos largos, estados vacíos y un cambio de DPI. Identificar versión y escala junto a las capturas. Las imágenes de concepto solo sirven como dirección artística.
