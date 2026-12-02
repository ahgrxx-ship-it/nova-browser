# M0020 CHECKLIST

## BLOQUE 0 — CERRAR M0019
- [ ] Perfil experimental limpio creado
- [ ] Navegador ejecutado con aceleración gráfica y sandbox
- [ ] Navegación HTTPS verificada
- [ ] Mediciones CPU/RAM/GPU completadas
- [ ] Compilación Release verificada
- [ ] Checkpoint estable subido

## BLOQUE 1 — PALETA VISUAL UNIFICADA
- [x] Paleta centralizada en Rust (liquid.rs)
- [x] Azules dominantes eliminados
- [x] Adaptadores C++ compatibles
- [x] Barras, pestañas, omnibox, sidebar, menús, home, islas, diálogos unificados
- [ ] Paleta centralizada en Rust (liquid.rs)
- [ ] Azules dominantes eliminados
- [ ] Adaptadores C++ compatibles
- [ ] Barras, pestañas, omnibox, sidebar, menús, home, islas, diálogos unificados

## BLOQUE 2 — ELIMINAR FRANJA INFERIOR
- [x] Franja negra inferior eliminada
- [x] Isla flotante compacta para accesos rápidos
- [x] Google, YouTube, Gmail, GitHub, Añadir acceso
- [x] Opción isla centrada o panel lateral integrado
- [ ] Franja negra inferior eliminada
- [ ] Isla flotante compacta para accesos rápidos
- [ ] Google, YouTube, Gmail, GitHub, Añadir acceso
- [ ] Opción isla centrada o panel lateral integrado

## BLOQUE 3 — RECONSTRUIR HOME
- [x] Orden: Brújula, NORT, Lema, Buscador, Isla
- [x] Layout adaptable y centrado
- [x] Alineación configurable
- [ ] Orden: Brújula, NORT, Lema, Buscador, Isla
- [ ] Layout adaptable y centrado
- [ ] Alineación configurable

## BLOQUE 4 — WALLPAPER ENGINE
- [ ] Seleccionar imagen local
- [ ] Ajuste cover/contain, posicionamiento
- [ ] Oscurecimiento y contraste regulable
- [ ] Fondos incluidos con licencias
- [ ] Persistencia por perfil
- [ ] Cálculo colores solo al cambiar

## BLOQUE 5 — FLOATING SIDEBAR
- [ ] Burbuja vertical 42-52 DIP
- [ ] Iconos: Inicio, Favoritos, Historial, Descargas, Extensiones, Rendimiento, Sincronización, Perfil, Ajustes
- [ ] Estados: Normal, Hover, Pressed, Selected, Focused, Disabled
- [ ] Ocultar, expandir, posición, reordenar, tooltips, paneles anclados

## BLOQUE 6 — FLOATING TOP BAR
- [ ] Pestañas flotantes con relieve
- [ ] Omnibox Liquid
- [ ] Botones navegación compactos
- [ ] Isla controles ventana
- [ ] Composición con contenido web
- [ ] Indicadores seguridad visibles

## BLOQUE 7 — LIQUID COMPONENT LIBRARY
- [ ] 18 componentes base implementados
- [ ] Materiales, bordes, tipografía, colores, sombras, estados, escalado, accesibilidad, animaciones compartidos
- [ ] liquid.rs ampliado

## BLOQUE 8 — LIQUID GLASS 2.0
- [ ] Materiales en capas: base, tinte, borde, reflejo, sombras
- [ ] DWM/Direct2D/DirectWrite/DirectComposition
- [ ] Acrylic transitorio, Mica principal
- [ ] Sin APIs privadas, sin opacidad ventana completa, sin desenfoques CPU

## BLOQUE 9 — MENÚS FLOTANTES
- [ ] GlassFlyout reutilizable
- [ ] Anclaje, posicionamiento, adaptabilidad, teclado, escape, foco, cierre exterior, submenús, scroll, selección, animaciones, accesibilidad

## BLOQUE 10 — MENÚ PRINCIPAL
- [ ] Filas compactas, iconos modernos, grupos organizados
- [ ] Acciones reales, sin duplicar Sidebar

## BLOQUE 11 — PERFILES
- [ ] Tarjeta Liquid: avatar, nombre, activo, cambio, crear, gestionar, estado conexión
- [ ] Conectado a backend

## BLOQUE 12 — FAVORITOS
- [ ] Buscador, carpetas, favicons, listas compactas, edición, eliminación, import/export, estados vacíos
- [ ] Virtualización/paginación

## BLOQUE 13 — HISTORIAL
- [ ] Agrupación cronológica, búsqueda, iconos, acciones contextuales, eliminación, navegación
- [ ] Carga eficiente

## BLOQUE 14 — DESCARGAS
- [ ] Icono, nombre, estado, progreso, tamaño, cancelar, abrir, mostrar carpeta
- [ ] Actualizaciones progreso eficientes

## BLOQUE 15 — EXTENSIONES
- [ ] Icono, nombre, estado, acciones, acceso admin real, estados vacíos

## BLOQUE 16 — FEATHER CONTROL CENTER
- [ ] CPU, RAM, GPU, pestañas activas/suspendidas, Feather, GameSense, modos rendimiento
- [ ] Actualización bajo demanda

## BLOQUE 17 — AJUSTES COMPLETOS
- [ ] 12 categorías, navegación lateral compacta, componentes Liquid, opciones no implementadas marcadas

## BLOQUE 18 — MENÚS RESTANTES
- [ ] Migración, Contraseñas, Sincronización, Bienvenida, Confirmaciones, Errores, Contextuales, Omnibox, Selectores
- [ ] Diálogos oficiales preservados

## BLOQUE 19 — ICON ENGINE
- [ ] Geometrías vectoriales, trazos uniformes, caché acotada, brújula NORT preservada

## BLOQUE 20 — MOTION ENGINE
- [ ] Animaciones 80-220ms, composición acelerada, sin bucles, respeta movimiento reducido

## BLOQUE 21 — THEMES
- [ ] LIQUID SIGNATURE, OBSIDIAN, SILVER, LITE
- [ ] Personalización transparencia, animaciones, fondo, densidad
- [ ] Persistencia por perfil

## BLOQUE 22 — WINDOWS NATIVE
- [ ] Snap, DPI multi-monitor, esquinas, maximización, restauración, pantalla completa, tema sistema, contraste, transparencia, icono taskbar, AppUserModelID, progreso descargas, Jump Lists

## BLOQUE 23 — RUST-FIRST
- [ ] Migración progresiva: estado gráfico, tokens, layout, eventos, animaciones, invalidación, recursos, preferencias, cachés, componentes
- [ ] windows-rs evaluado

## BLOQUE 24 — OPTIMIZACIÓN GRÁFICA EXTREMA
- [ ] Reutilización COM, cachés pinceles/gradientes/geometrías, recuperación dispositivo, invalidación parcial, renderizado evento-driven, suspensión minimizado, cachés acotadas

## BLOQUE 25 — PRUEBAS VISUALES
- [ ] 18 capturas reales en múltiples DPI y tamaños
- [ ] Contraste, foco, accesibilidad, alineación, navegación

## BLOQUE 26 — BENCHMARKS
- [ ] M0019 vs M0020 Liquid vs M0020 Lite
- [ ] CPU reposo <0.5%, minimizado, RAM, GPU, DWM, menús 100 ciclos, pestañas, arranque, navegación, fugas

## BLOQUE 27 — GITHUB
- [ ] Commits/push por bloques funcionales
- [ ] PR hacia mission-014/project-beta con cambios, capturas, tests, benchmarks, problemas, contratos Codex

## BLOQUE 28 — ENTREGA FINAL
- [ ] NORT.exe, NORT-Setup-x64.exe, NORT-Portable-x64.zip, SHA256SUMS.txt
- [ ] Acceso directo escritorio, perfil experimental independiente
- [ ] Verificado ejecutable abre correctamente
