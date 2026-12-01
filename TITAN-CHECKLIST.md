# TITAN CHECKLIST

## FASE 0 — AUDITORÍA REAL DEL ESTADO ACTUAL
- [ ] git status, log, diff revisados
- [ ] Rama activa confirmada
- [ ] Bloques pendientes M0020 identificados
- [ ] AGENTS.md leído
- [ ] Skills NORT revisadas
- [ ] Sistema de compilación verificado
- [ ] Compilaciones actuales localizadas
- [ ] Navegador ejecutado e inspeccionado
- [ ] Todos los menús existentes inspeccionados
- [ ] Matriz de cobertura técnica creada

## FASE 1 — SKILLS Y METODOLOGÍA
- [ ] Skills activadas y ampliadas
- [ ] Procedimientos concretos documentados
- [ ] Criterios de validación definidos

## FASE 2 — CORREGIR COMPLETAMENTE LA SIDEBAR
- [ ] Z-order corregido
- [ ] Hit testing funcionando
- [ ] Posiciones relativas/DPI correctas
- [ ] Foco y eventos de ratón OK
- [ ] Repintado sin parpadeo
- [ ] Transparencia correcta
- [ ] Redimensionamiento/maximización/pantalla completa OK
- [ ] Visibilidad gestionada
- [ ] Recursos liberados
- [ ] No bloquea clics en páginas
- [ ] No desaparece inesperadamente
- [ ] No deja zonas invisibles
- [ ] Paneles se abren junto al icono
- [ ] Foco se restaura al cerrar
- [ ] Atajos funcionan
- [ ] Sin trabajo continuo en reposo
- [ ] Pruebas de regresión realizadas

## FASE 3 � NORT NATIVE UI CORE
- [x] liquid/ module structure creada
- [x] theme, palette, geometry, layout, state, events, resources, materials, components, animation, accessibility, invalidation, composition
- [x] windows-rs integrado donde aporte mejora
- [x] Estado visual, IDs, interacci�n, layout, recursos, eventos, animaciones, preferencias, cach�s, invalidaci�n centralizados
- [ ] liquid/ module structure creada
- [ ] theme, palette, geometry, layout, state, events, resources, materials, components, animation, accessibility, invalidation, composition
- [ ] windows-rs integrado donde aporte mejora
- [ ] Estado visual, IDs, interacción, layout, recursos, eventos, animaciones, preferencias, cachés, invalidación centralizados

## FASE 4 � INTEROPERABILIDAD RUST/C++
- [x] FFI auditado: repr(C), alineaci�n, tama�os, ownership, lifecycle, punteros, enums, errores, ABI, memoria, panic-safety
- [x] Pruebas de tama�os/valores compartidos
- [x] Contratos claros documentados
- [ ] FFI auditado: repr(C), alineación, tamaños, ownership, lifecycle, punteros, enums, errores, ABI, memoria, panic-safety
- [ ] Pruebas de tamaños/valores compartidos
- [ ] Contratos claros documentados

## FASE 5 � DESIGN SYSTEM TITAN
- [x] Paleta monocrom�tica reconstruida (Obsidian #09090B, Carbon #111113, Graphite #1B1B1E, Smoke #303034, Silver #D6D6D8, Text #F5F5F5, Muted #A7A7AB)
- [x] Azules eliminados
- [x] Colores, m�rgenes, radios, tipograf�a, transparencias, separaciones, elevaciones, sombras, estados centralizados
- [x] Rust, C++, Home usan tokens compatibles
- [ ] Paleta monocromática reconstruida (Obsidian #09090B, Carbon #111113, Graphite #1B1B1E, Smoke #303034, Silver #D6D6D8, Text #F5F5F5, Muted #A7A7AB)
- [ ] Azules eliminados
- [ ] Colores, márgenes, radios, tipografía, transparencias, separaciones, elevaciones, sombras, estados centralizados
- [ ] Rust, C++, Home usan tokens compatibles

## FASE 6 — LIQUID MATERIAL ENGINE
- [ ] 6 materiales: Liquid Dark, Frosted Glass, Smoked Glass, Obsidian Solid, Silver Glass, Lite Solid
- [ ] Cada material: tinte, opacidad, borde, reflejo, sombra, elevación, contraste, comportamiento Windows, fallback
- [ ] Direct2D/DirectWrite/DirectComposition/Windows Composition evaluados
- [ ] DWM usado cuando disponible
- [ ] No APIs privadas, no capturas escritorio, no blur CPU continuo

## FASE 7 — FLOATING CHROME REVOLUTION
- [ ] Barra superior reconstruida: pestañas flotantes, omnibox cristal, navegación compacta, controles ventana agrupados
- [ ] Composición contenido web investigada
- [ ] Origen, seguridad, accesibilidad, navegación fiable mantenidos
- [ ] No suplantación visual posible

## FASE 8 — TAB ENGINE VISUAL
- [ ] Pestañas activas elevadas, inactivas discretas, favicons, cierre, carga, audio, suspendido, fijado, menú contextual, reordenación, overflow, adaptación
- [ ] Repintado selectivo (no todas al cambiar una)
- [ ] 1/5/10/20/50 pestañas probadas

## FASE 9 — OMNIBOX PREMIUM
- [ ] Superficie Liquid, texto legible, foco, selección, sugerencias, historial, favoritos, iconos contextuales, teclado, escape, vacíos, URLs largas
- [ ] Paginación/límites, no bloqueo UI, indicadores reales

## FASE 10 — FLOATING SIDEBAR 2.0
- [ ] Burbuja vertical Liquid, no barra sólida
- [ ] Agrupaciones, separadores, selección, tooltips, apertura contextual, ocultación, posición izq/der, tamaño adaptable, estados compactos
- [ ] Inicio, Favoritos, Historial, Descargas, Extensiones, Feather, Perfil, Sincronización, Ajustes integrados
- [ ] Accesos directos web configurables

## FASE 11 — GLASS FLYOUT ENGINE
- [ ] Sistema compartido: anclaje, apertura lateral/superior/inferior, límites monitor, flip auto, DPI, animaciones, scroll, foco, escape, cierre exterior, submenús, teclado, accesibilidad
- [ ] Paneles compactos, coherentes
- [ ] Ciclo de vida probado

## FASE 12 — COMPONENT LIBRARY
- [ ] 18 componentes implementados con integración real, estados, layout, eventos, accesibilidad, validación visual

## FASE 13 — HOME SIGNATURE
- [ ] Brújula, NORT, Lema, Buscador, Accesos rápidos agrupados correctamente
- [ ] Sin espacios excesivos, sin posiciones absolutas rotas
- [ ] Franja inferior eliminada
- [ ] Wallpaper toda la superficie
- [ ] Accesos en burbuja o sidebar (no duplicados)

## FASE 14 — WALLPAPER ENGINE AVANZADO
- [ ] Imagen local, fondos originales, cover/contain, posicionamiento, oscurecimiento, brillo, contraste, preview, restauración, persistencia por perfil
- [ ] Decodificación fuera de hilo UI, límites de tamaño, colores representativos solo al cambiar

## FASE 15 — PERFILES
- [ ] Avatar, identidad, activo, cambio, crear, gestionar, estado conexión real
- [ ] Tarjeta compacta elegante, backend conectado, aislamiento verificado

## FASE 16 — FAVORITOS
- [ ] Búsqueda, carpetas, favicons, navegación, edición, eliminación, import/export, vacíos, menús contextuales
- [ ] Virtualización/paginación, conjuntos grandes probados

## FASE 17 — HISTORIAL
- [ ] Agrupación cronológica, búsqueda, paginación, favicons, acciones contextuales, navegación, eliminación autorizada
- [ ] Sin consultas pesadas en hilo UI, privacidad/aislamiento

## FASE 18 — DESCARGAS
- [ ] Icono, nombre, estado, progreso, tamaño, acciones, cancelar, abrir, mostrar carpeta
- [ ] Actualización filas modificadas, no repintado completo, seguridad mantenida

## FASE 19 — EXTENSIONES
- [ ] Nombre, icono, estado, permisos, acciones, admin real, vacíos
- [ ] No motor paralelo, no simulación

## FASE 20 — FEATHER CONTROL CENTER
- [ ] CPU, RAM, GPU, pestañas, Feather, GameSense, modos rendimiento
- [ ] Métricas reales, muestreo bajo frecuencia, actualización bajo demanda, consumo ~0 cerrado

## FASE 21 — AJUSTES COMPLETOS
- [ ] 13 categorías, navegación lateral, buscador, controles compactos, toggles, selectores, sliders, estados, descripciones, restauración
- [ ] Opciones funcionan o marcadas no disponibles

## FASE 22 — REDISEÑO DE TODOS LOS DIÁLOGOS
- [ ] Menú principal, bienvenida, migración, sincronización, contraseñas, confirmaciones, errores, contextuales, selectores, formularios, tooltips, omnibox
- [ ] Layouts reconstruidos, diálogos oficiales preservados, no simulación

## FASE 23 — VECTOR ICON ENGINE
- [ ] Geometrías reutilizables, caché por dispositivo, escalado DPI, alineación óptica, trazos uniformes, antialiasing, estados, fallbacks
- [ ] No recrear geometrías por repintado, recuperación dispositivo, brújula preservada

## FASE 24 — MOTION ENGINE
- [ ] Animaciones: hover, pulsación, selección, apertura, cierre, expansión, contracción, cambio pestaña, tema, paneles
- [ ] 80-220ms, composición acelerada, centralizado en Rust, sin timers permanentes, respeta movimiento reducido

## FASE 25 — TEMAS Y PERSONALIZACIÓN
- [ ] 4 temas completos: LIQUID SIGNATURE, OBSIDIAN, SILVER, LITE
- [ ] Funcionalidad completa en todos
- [ ] Configuración: transparencia, intensidad, animaciones, densidad, wallpaper, sidebar, accesos, tema sistema
- [ ] Por perfil, sin reinicio obligatorio

## FASE 26 — WINDOWS ECOSYSTEM
- [ ] Snap, arrastrar, maximizar, restaurar, multi-monitor, DPI/monitor, AppUserModelID, iconos, taskbar, progreso descargas, Jump Lists, notificaciones, multimedia, explorador, transparencia, contraste, energía
- [ ] Registro oficial como navegador, no forzar asociaciones

## FASE 27 — ACCESIBILIDAD
- [ ] Teclado completo, foco visible, orden lógico, tooltips, nombres, estados, contraste, alto contraste, movimiento reducido, UI Automation

## FASE 28 — OPTIMIZACIÓN GRÁFICA EXTREMA
- [ ] Allocations, copias, pinceles, gradientes, geometrías, buffers, texturas, GDI, COM, DWM, Direct2D, timers, despertares, invalidaciones, repintados auditados
- [ ] liquid_paint.cpp: caché invalida al perder dispositivo, no pinceles de RT destruidos, límites caché, reutilización, liberación, no trabajo continuo en reposo, rutas ligeras minimizado

## FASE 29 — CPU PROFILING
- [ ] WPR/WPA/ETW usado, CPU árbol completo, proceso principal, hilos UI, actividad gráfica, DWM, despertares, timers, repintado medidos
- [ ] Causas reales optimizadas, no trabajo trasladado a DWM
- [ ] Home reposo <0.5%, minimizado <0.2% (equipo ref)

## FASE 30 — MEMORY PROFILING
- [ ] RAM privada, working set, bytes, recursos gráficos, cachés, imágenes, crecimiento, fugas, handles, GDI, USER
- [ ] Árbol completo, ciclos repetidos, estabilización verificada

## FASE 31 — STRESS TESTING
- [ ] 100 ciclos: abrir/cerrar paneles, cambiar pestañas, temas, sidebar, maximizar/restaurar, ventanas, wallpaper, navegar, cerrar/iniciar
- [ ] Estabilidad, consumo, recursos verificados

## FASE 32 — SOAK TEST
- [ ] >=60 min navegación, menús, pestañas, sidebar, preferencias, reposo/actividad
- [ ] Consumo/handles/memoria registrados, crecimiento sostenido investigado

## FASE 33 — VISUAL QUALITY LAB
- [ ] Capturas reales todas las superficies, comparación con referencia
- [ ] Márgenes, alineación, tipografía, contraste, radios, profundidad, sombras, transparencia, iconografía, consistencia, densidad, distribución corregidos
- [ ] Iteraciones visuales múltiples, calidad comercial

## FASE 34 — PRUEBAS DE NAVEGACIÓN REAL
- [ ] Home, claras, oscuras, Google, YouTube, Gmail, GitHub, formularios, scroll, vídeo
- [ ] Barra, sidebar, menús, foco, eventos, scroll, navegación, pantalla completa
- [ ] Sandbox y aceleración normales, no --no-sandbox/--disable-gpu

## FASE 35 — MULTI-DPI Y RESOLUCIONES
- [ ] 100%, 125%, 150%, 200% probados
- [ ] Ventana pequeña, maximizada, 1080p, superiores, multi-monitor

## FASE 36 — BENCHMARK LAB
- [ ] M0019 vs M0020 anterior vs Titan Liquid vs Titan Lite comparados
- [ ] Condiciones equivalentes, repeticiones
- [ ] Arranque frío/caliente, CPU reposo/minimizado, RAM, GPU, DWM, menús, latencia, pestañas, navegación
- [ ] Resultados pos/neg conservados, regresiones investigadas

## FASE 37 — BUILD ENGINEERING
- [ ] Compilación reproducible: Rust, CMake, MSVC, Windows SDK, PowerShell, CEF detectados
- [ ] Reutilización builds compatibles, sin rebuilds innecesarios
- [ ] Códigos salida reales, stderr warnings no fatales, errores auténticos no ignorados
- [ ] cargo fmt/check/clippy/test, CTest, Release

## FASE 38 — GITHUB
- [ ] Commits/push por bloques funcionales
- [ ] Código, pruebas, scripts, docs, skills, resultados, capturas sin datos privados
- [ ] No credenciales/binarios gigantes en Git
- [ ] PR hacia mission-014/project-beta, no auto-fusión, Codex coordinado

## FASE 39 — ENTREGA FINAL
- [ ] NORT Project Titan Experimental en C:\Users\Admin\Desktop\NORT-Builds\M0020-Titan
- [ ] NORT.exe, NORT-Setup-x64.exe, NORT-Portable-x64.zip, SHA256SUMS.txt
- [ ] Acceso directo escritorio, perfil experimental independiente
- [ ] Verificado abre, versiones anteriores conservadas, sin sobrescribir perfiles

## FASE 40 — SEGUNDA AUDITORÍA
- [ ] Bugs no detectados, componentes antiguos, diferencias paleta, controles desalineados, menús sin integrar, funciones incompletas, recursos sin liberar, regresiones, accesibilidad, asignaciones, dependencias
- [ ] Problemas reales corregidos, pruebas re-ejecutadas, recompilar
