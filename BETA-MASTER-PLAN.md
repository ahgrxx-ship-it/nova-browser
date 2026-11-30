> Actualización 30-11-2026: [Liquid Experience & Feather CPU 3.0](MISSION-014-LIQUID-CPU.md), conservada íntegra, prevalece en prioridades y diseño sobre Slate: P0 Omnibox/perfilado CPU/seguridad; P1 recursos; P2 Google/migración; P3 extensiones/contraseñas; P4 Liquid; P5 QA. El objetivo CPU 15 % no es un límite artificial. Las cifras preliminares del propietario no son benchmarks controlados. Las referencias visuales mencionadas no llegaron con este adjunto de texto.

> Actualización recibida: [PERFORMANCE & GOOGLE ECOSYSTEM](MISSION-014-PERFORMANCE-GOOGLE.md), conservada íntegra. Prioridades actuales P0 compilación local/seguridad, P1 rendimiento, P2 Google, P3 diseño y P4 extensiones/contraseñas. Las proporciones orientativas son 50/30/10/10. Las 34 secciones originales y sus puertas siguen conservadas; las funciones secundarias quedan aplazadas. El propietario autorizó instalar MSVC, Windows SDK, CMake e Inno Setup. La compilación local y el parche CEF 156.0.32 / Chromium .109 están en preparación; no se declara Beta.

> Checkpoint 29-11-2026: fuente 2e47510 publicada en PR #16. Rust y todas las pruebas funcionales Windows 46293811553 aprobadas: reapertura persistente/portable, actualización 0.12, cola serial de cinco páginas y HTTP 404/503. El job falló solo al subir artefactos por cuota; no hay binario nuevo descargable ni Beta validada. Continúan pendientes la revisión de parches CEF y las demás fases/puertas de aceptación.

| Fase | Alcance | Estado | Puerta de salida |
|---|---|---|---|
| A | M013, arquitectura, base de medición | Compilación local recuperada; reapertura persistente vuelve a fallar en CI 46326957619 | Persistencia/actualización/CI reproducibles |
| B | Feather, Instant, GameSense | Parcial; cola serial comprobada | Estados y costes medidos, trabajo protegido |
| C | Google, medios, permisos | Pendiente | Matriz reproducible, flujos oficiales |
| D | Liquid, navegación diaria, biblioteca | Slate heredado; Omnibox corregido; Liquid pendiente | UI real, teclado y DPI comprobados |
| E | Credenciales, datos, extensiones, Sync | Deshabilitado / diseño | Revisión de seguridad e integración real |
| F | Distribución, confianza, resistencia | Preview 1/2/3 locales sin firma; reapertura, puertas Beta y artefactos pendientes | Sección 33; si no, solo Preview/Alpha |

# NORT BROWSER — MISIÓN 014
## PROJECT BETA: THE NEXT GENERATION
Versión objetivo: NORT 0.20.0 Beta 1
Lema: More speed. Less waste.

## 1. DIRECTIVA PRINCIPAL

Actúa como un equipo completo de desarrollo de navegadores de nivel comercial, especializado en:

- Arquitectura de navegadores.
- Rust y C++.
- Chromium y CEF.
- Optimización avanzada de Windows.
- Ingeniería de rendimiento.
- Seguridad informática.
- Diseño profesional UI/UX.
- Compatibilidad web.
- Control de calidad.
- Distribución de software.

Esta es la misión más importante y ambiciosa de NORT hasta ahora.

Nuestro objetivo es abandonar la fase de prototipo y alcanzar una primera beta privada realmente utilizable como navegador diario.

NORT debe ser rápido, ligero, elegante, seguro, compatible, estable y fácil de utilizar.

No queremos un clon genérico de Chromium. Queremos un producto con identidad propia y una ventaja tecnológica real en eficiencia.

Cada función debe estar implementada, integrada, probada y documentada.

No quiero funciones simuladas, botones decorativos, métricas inventadas ni promesas sin evidencias.

## 2. CONTEXTO Y CONTINUIDAD

Proyecto:
<Desktop>/nova-browser

Repositorio privado:
ahgrxx-ship-it/nova-browser

Base prevista:
PR #15, Misión 013.

Nueva rama:
mission-014/project-beta

Antes de empezar, inspecciona el estado final real de la Misión 013, incluidos cambios locales, commits, pruebas y resultados de CI.

La información disponible indica:

- Feather con políticas adaptativas.
- Histéresis y protección tras interacción.
- Descarte manual de vistas CEF.
- Confirmación antes de descargar una pestaña.
- Respeto de beforeunload.
- Conservación de metadatos.
- Recuperación mediante navegación real.
- GameSense manual.
- Restauración progresiva.
- Monitorización real de recursos.
- Pruebas con 5, 10 y 20 pestañas.
- Protección de formularios sintéticos comprobada.
- Correcciones de carreras durante el cierre.
- Corrección en desarrollo de navegación temprana durante Home.

No asumas que todos estos cambios están definitivamente validados.

Resuelve primero cualquier regresión pendiente.

Conserva las versiones anteriores, los datos personales y todo el trabajo útil.

No modifiques main, no fusiones automáticamente PR y no publiques el repositorio.

## 3. FILOSOFÍA DEL PRODUCTO

Nuestro público objetivo incluye ordenadores con:

- 4 GB de RAM.
- 8 GB de RAM.
- 16 GB de RAM.
- Procesadores antiguos o modestos.
- Gráficas integradas y dedicadas.
- Equipos utilizados simultáneamente para estudiar, trabajar y jugar.

Equipo de referencia:

- Ryzen 5 3500.
- NVIDIA GTX 1650.
- Windows 11 x64.
- SSD.

Prioridades:

1. Seguridad.
2. Estabilidad.
3. Compatibilidad.
4. Fluidez.
5. Eficiencia.
6. Experiencia visual.

El navegador debe consumir únicamente los recursos necesarios.

No reducir artificialmente el consumo a costa de perder datos, aumentar paginación, empeorar la navegación o debilitar la seguridad.

## 4. AUDITORÍA DE ARQUITECTURA

Revisar la arquitectura completa.

Evaluar:

- Rust como coordinador de políticas y recursos.
- CEF como motor web.
- C++ como integración nativa.
- Frontera Rust/C++.
- Gestión de memoria.
- Ciclo de vida de procesos.
- Comunicación entre componentes.
- Dependencias.
- Operaciones bloqueantes.
- Duplicación de código.
- Mantenibilidad.

Investigar si las limitaciones actuales de CEF Alloy afectan seriamente a:

- Autenticación Google.
- Extensiones.
- Gestor de contraseñas.
- Códecs.
- Permisos.
- Compatibilidad web.

Comparar CEF Alloy, CEF Chrome Runtime y alternativas basadas en Chromium.

No cambiar de arquitectura impulsivamente.

Si una alternativa es claramente superior, realizar una prueba aislada y reversible, documentando costes, seguridad, mantenimiento y compatibilidad.

No reescribir Chromium ni añadir un segundo motor web.

## 5. FEATHER ENGINE 3.0

Construir un sistema avanzado de gestión adaptativa de recursos.

### Ciclo de vida de pestañas

Implementar estados verificables:

- Activa.
- Visible.
- Segundo plano.
- Inactiva.
- Protegida.
- Candidata a optimización.
- Pendiente de carga.
- Descargada.
- Restaurándose.

Distinguir entre reducir actividad, congelar una página y destruir una vista CEF.

No representar estas operaciones como equivalentes.

### Optimización inteligente

Evaluar:

- Presión real de memoria.
- Tiempo de inactividad.
- Interacción reciente.
- Actividad multimedia.
- Navegación en curso.
- Descargas.
- Formularios.
- Edición de documentos.
- Videollamadas.
- Pestañas fijadas.
- Exclusiones.
- Coste estimado de restauración.

Proteger las páginas cuyo estado no pueda recuperarse.

No considerar beforeunload como garantía suficiente de que no existe trabajo sin guardar.

El descarte automático solo podrá activarse cuando exista una política conservadora y señales suficientemente fiables.

Si no es posible garantizarlo, mantener descarte manual o limitado a sitios expresamente autorizados.

### Gestión adaptativa

Implementar:

- Histéresis.
- Periodos de protección.
- Límites de acciones simultáneas.
- Muestreo adaptativo.
- Presupuestos de recursos.
- Protección contra ciclos repetitivos de descarga y restauración.
- Priorización de la pestaña activa.
- Recuperación eficiente.

Evaluar las capacidades oficiales de Chromium y Windows antes de implementar cada mecanismo.

No terminar renderizadores forzosamente ni vaciar indiscriminadamente el working set.

## 6. FEATHER CONTROL CENTER 3.0

Crear un panel de rendimiento profesional.

Mostrar:

- RAM total del árbol de procesos.
- Memoria privada.
- CPU.
- Presión de memoria.
- Procesos activos.
- Pestañas cargadas.
- Pestañas pendientes.
- Pestañas descargadas.
- Pestañas protegidas.
- Estado de GameSense.
- Motivos de protección conocidos.

Permitir:

- Optimizar pestañas elegibles.
- Configurar exclusiones.
- Seleccionar políticas.
- Consultar estadísticas recientes.
- Restaurar valores predeterminados.

Perfiles:

- Equilibrado.
- Ahorro de memoria.
- Máxima fluidez.
- Gaming.

No inventar consumo por pestaña cuando varios sitios compartan procesos.

El panel no debe mantener una monitorización costosa cuando está cerrado.

## 7. INSTANT EXPERIENCE 2.0

Optimizar toda la experiencia interactiva.

Medir y mejorar:

- Arranque frío y caliente.
- Primera ventana utilizable.
- Apertura de pestañas.
- Cambio entre pestañas.
- Escritura en la barra de direcciones.
- Apertura de menús.
- Navegación.
- Restauración de sesión.
- Redimensionamiento.
- Cierre.

Investigar:

- Bloqueos del hilo principal.
- Consultas SQLite.
- Inicializaciones redundantes.
- Carga de recursos.
- Temporizadores.
- Repintados.
- Asignaciones de memoria.
- Contención entre hilos.

Utilizar carga diferida de componentes secundarios.

Evitar animaciones continuas.

La fluidez debe ser real, no una ilusión conseguida mostrando ventanas vacías.

## 8. GAMESENSE 2.0

Mejorar el modo gaming.

Mantener activación manual.

Investigar detección automática mediante mecanismos oficiales y no invasivos de Windows.

Cuando GameSense esté activo:

- Reducir tareas secundarias.
- Evitar precargas.
- Reducir frecuencia de monitorización.
- Optimizar pestañas elegibles.
- Priorizar eficiencia en segundo plano.
- Mantener audio, descargas y trabajo importante.

Evaluar EcoQoS para tareas compatibles.

Restaurar el comportamiento normal al desactivar el modo.

No modificar juegos, anticheat, controladores ni procesos externos.

No prometer aumentos de FPS sin pruebas reproducibles.

## 9. NORT DESIGN SYSTEM 3.0

Realizar un rediseño integral de la experiencia visual.

La interfaz debe transmitir calidad comercial, no apariencia de aplicación experimental.

Mantener la identidad Slate:

- Fondo: #101118.
- Superficies: #1E2130.
- Selección: #303445.
- Texto principal: #F5F6FA.
- Texto secundario: #9A9EAF.
- Bordes: #363A4C.

Conservar la brújula original.

Establecer un sistema reutilizable de:

- Tipografía.
- Espaciado.
- Iconografía vectorial.
- Botones.
- Menús.
- Tarjetas.
- Campos.
- Estados hover.
- Foco.
- Selección.
- Advertencias.
- Diálogos.
- Accesibilidad.

Evitar estética gaming, neones, efectos pesados y controles anticuados.

Revisar la calidad de Chrome, Edge, Brave, Firefox, Arc y otros productos modernos como referencia de diseño, sin copiar sus identidades.

No añadir Electron ni frameworks pesados innecesarios.

## 10. INTERFAZ PRINCIPAL

Perfeccionar:

- Barra de pestañas.
- Favicons.
- Títulos.
- Botones de cierre.
- Pestañas fijadas.
- Reordenación.
- Duplicación.
- Recuperación de pestañas cerradas.
- Menú contextual.
- Desbordamiento de pestañas.
- Barra de direcciones.
- Indicador real de conexión.
- Favoritos.
- Descargas.
- Perfil.
- Menú principal.

Implementar una barra de direcciones inteligente:

- Sugerencias locales.
- Favoritos.
- Historial.
- Navegación directa.
- Búsqueda.
- Autocompletado.
- Navegación mediante teclado.

No enviar automáticamente el historial ni las pulsaciones del usuario a servicios externos.

Permitir configurar sugerencias remotas si existe una integración legítima y transparente.

Revisar todos los atajos habituales de navegación.

Probar escalado DPI al 100%, 125%, 150% y 200%.

## 11. NORT HOME 3.0

Crear una página de inicio premium.

Incluir:

- Brújula oficial.
- Nombre NORT.
- Lema More speed. Less waste.
- Buscador central.
- Accesos rápidos personalizables.
- Motor de búsqueda configurable.
- Accesos a favoritos e historial cuando sean útiles.
- Personalización ligera.
- Tema oscuro y claro.

No añadir noticias, publicidad, rastreadores ni fondos animados.

Priorizar aparición inmediata y consumo mínimo.

## 12. BIENVENIDA Y MIGRACIÓN

Construir un asistente profesional de primera configuración.

Flujo:

1. Bienvenido a NORT.
2. Selección de idioma.
3. Creación de perfil.
4. Migración desde otro navegador.
5. Motor de búsqueda.
6. Configuración de rendimiento.
7. Todo listo.

Permitir saltar todos los pasos opcionales.

No exigir cuentas.

No mostrar sincronización falsa.

Investigar migración autorizada desde Chrome, Edge, Brave y Firefox.

Importar categorías compatibles mediante métodos oficiales o exportaciones explícitas.

Permitir vista previa, selección y confirmación.

No modificar los datos originales.

## 13. GOOGLE ECOSYSTEM 3.0

Esta es una prioridad fundamental.

Validar:

- Google Accounts.
- Gmail.
- YouTube.
- Google Drive.
- Google Docs.
- Google Sheets.
- Google Slides.
- Google Calendar.
- Google Maps.
- Google Photos.
- Google Meet.

Comprobar:

- Autenticación legítima.
- MFA.
- Redirecciones.
- Cookies.
- Persistencia.
- Almacenamiento web.
- Ventanas emergentes.
- Permisos.
- Subida y descarga de archivos.
- Edición de documentos.
- Audio y vídeo.

Utilizar cuentas de prueba autorizadas o preparar pruebas manuales para el propietario.

No solicitar contraseñas de Google mediante interfaces propias.

No extraer cookies, credenciales ni tokens de Chrome.

No falsificar la identidad del navegador para eludir restricciones.

Si Google rechaza el inicio de sesión por limitaciones de CEF, investigar soluciones oficiales y evaluar Chrome Runtime mediante una prueba aislada.

Diferenciar claramente:

- Inicio de sesión en servicios Google.
- Persistencia local.
- Migración.
- APIs públicas autorizadas.
- Chrome Sync.
- NORT Sync.

No utilizar APIs privadas de Chrome Sync sin autorización.

El objetivo es conseguir una experiencia familiar para usuarios de Chrome dentro de las posibilidades técnicas y legales reales.

## 14. PASSWORD MANAGER

Implementar un gestor de contraseñas seguro:

- Cifrado mediante mecanismos oficiales de Windows.
- Separación entre perfiles.
- Autocompletado vinculado al origen legítimo.
- Confirmación para mostrar contraseñas.
- Importación mediante métodos autorizados.
- Gestión, búsqueda y eliminación de credenciales.

No almacenar contraseñas en texto plano, extraer almacenes protegidos ni implementar criptografía casera. Utilizar credenciales sintéticas en las pruebas.

Si no supera la revisión de seguridad, mantenerlo deshabilitado.

## 15. AUTOCOMPLETADO

Implementar almacenamiento opcional de nombres, direcciones, correos electrónicos y datos de contacto.

Permitir editar y eliminar información.

No almacenar tarjetas bancarias hasta disponer de una arquitectura específica y segura.

## 16. EXTENSIONS ENGINE

Investigar y desarrollar compatibilidad real con extensiones Chromium:

- Manifest V3.
- Content scripts.
- Service workers.
- Permisos.
- Storage.
- Mensajería.
- Acciones y ventanas emergentes.
- Administrador de extensiones.

Evaluar CEF Alloy y Chrome Runtime.

Probar extensiones benignas mediante instalaciones locales controladas.

No prometer compatibilidad con Chrome Web Store sin demostrarla.

## 17. PRIVACIDAD Y SEGURIDAD

Implementar o validar:

- Navegación privada.
- Permisos individuales por sitio.
- Cámara, micrófono y ubicación.
- Notificaciones.
- Ventanas emergentes.
- Gestión de cookies.
- Borrado de datos.
- Certificados y HTTPS.
- Protección frente a phishing y malware mediante mecanismos legítimos.

La navegación privada debe utilizar contextos aislados.

No afirmar que existe protección antiphishing si no está operativa.

## 18. MEDIA ENGINE 2.0

Mejorar compatibilidad y eficiencia multimedia.

Investigar H.264, AAC, VP9, AV1, WebRTC, aceleración gráfica, decodificación por hardware y DRM autorizado.

Comprobar YouTube desde 720p hasta 4K60, audio en segundo plano, videollamadas y vídeos HTML5.

Medir CPU, GPU, memoria y fotogramas perdidos.

Investigar por qué NORT puede consumir más CPU que Chrome reproduciendo vídeo.

Respetar licencias y no eludir DRM.

## 19. FUNCIONES DE NAVEGACIÓN DIARIA

Implementar o completar:

- Visor PDF.
- Búsqueda dentro de páginas.
- Zoom por sitio.
- Impresión.
- Guardar páginas.
- Menús contextuales.
- Apertura autorizada de archivos locales.
- Pantalla completa.
- Gestión de ventanas.
- Arrastrar y soltar.
- Pestañas fijadas.
- Recuperación de pestañas cerradas.
- Indicadores de audio.
- Silenciar pestañas.

Utilizar las capacidades oficiales de Chromium y CEF.

## 20. NORT LIBRARY

Unificar favoritos, historial y descargas en una biblioteca profesional.

Incluir buscador, carpetas, organización, renombrado, importación, exportación, agrupación por fecha, eliminación y paginación.

Mejorar descargas con progreso, velocidad, cancelación, historial, apertura de carpeta, reintento y pausa/reanudación cuando exista soporte real.

Mantener las operaciones pesadas fuera del hilo principal.

## 21. NORT SETTINGS

Crear una configuración completa:

- General.
- Apariencia.
- Inicio.
- Perfiles.
- Búsqueda.
- Privacidad.
- Seguridad.
- Permisos.
- Contraseñas.
- Descargas.
- Extensiones.
- Rendimiento.
- Idioma.
- Accesibilidad.
- Acerca de NORT.

Añadir búsqueda de ajustes y persistencia.

No mostrar opciones falsas ni botones sin funcionalidad.

## 22. INTERNACIONALIZACIÓN Y ACCESIBILIDAD

Completar español e inglés.

Detectar idioma del sistema y permitir modificarlo.

Centralizar traducciones.

Revisar navegación mediante teclado, lectores de pantalla, contraste, orden de foco y escalado DPI hasta el 200%.

## 23. NORT SYNC

Diseñar una arquitectura propia de sincronización:

- Favoritos.
- Preferencias.
- Pestañas.
- Historial opcional.
- Gestión de dispositivos.
- Resolución de conflictos.
- Cifrado de extremo a extremo.
- Revocación de dispositivos.

Desarrollar un prototipo local si resulta viable.

No contratar infraestructura de pago ni utilizar APIs privadas de Chrome Sync.

No sincronizar credenciales reales hasta disponer de una arquitectura auditada.

## 24. ESTABILIDAD Y RECUPERACIÓN

Implementar mecanismos de recuperación ante:

- Cierres inesperados.
- Corrupción de SQLite.
- Fallos de renderizadores.
- Fallos de red.
- Descargas interrumpidas.
- Errores de migración.
- Corrupción de preferencias.

Utilizar migraciones transaccionales y diagnósticos sin datos sensibles.

Investigar el antiguo error 0xc0000005 sin declararlo solucionado hasta disponer de evidencias.

No enviar telemetría sin consentimiento.

## 25. NORT UPDATE

Diseñar una infraestructura segura de actualizaciones:

- Manifiestos autenticados.
- Firma de paquetes.
- Verificación de integridad.
- Protección contra manipulaciones y downgrade malicioso.
- Instalación transaccional.
- Recuperación ante fallos.
- Conservación de perfiles.
- Canales Beta y Stable.

Los hashes por sí solos no autentican al distribuidor.

No activar actualizaciones automáticas remotas sin una cadena de confianza válida.

Investigar Authenticode, pero no comprar certificados sin autorización.

Mientras tanto, utilizar actualizaciones manuales para pruebas privadas.

## 26. BENCHMARK LAB

Comparar NORT 0.12, 0.13 y Beta frente a Chrome, Edge, Brave y Firefox cuando estén disponibles.

Utilizar perfiles de prueba equivalentes.

Escenarios:

- Arranque frío y caliente.
- Home.
- 1, 5, 10 y 20 pestañas cargadas.
- 50 pestañas pendientes.
- Pestañas descargadas.
- Restauración de sesiones.
- Vídeo 1080p y 4K.
- Segundo plano.
- Presión de memoria.
- GameSense.
- Navegación interactiva.

Medir RAM privada, working set, memoria comprometida, CPU, GPU, latencia, actividad de disco, fotogramas perdidos y recuperación.

Contabilizar todo el árbol de procesos.

Realizar tres repeticiones cuando sea viable.

No comparar pestañas descargadas de NORT con páginas activas de Chrome como si fueran cargas equivalentes.

Conservar resultados desfavorables e incompletos.

## 27. OBJETIVOS DE RENDIMIENTO

Objetivos orientativos:

- Reducir entre 25% y 40% la RAM frente a Chrome en escenarios equivalentes donde sea viable.
- CPU en reposo inferior al 1%.
- Arranque caliente inferior a un segundo hasta interfaz utilizable.
- Cambio rápido entre pestañas.
- Recuperación eficiente.
- Navegación básica fluida con 4 GB de RAM.
- Buena experiencia multipestaña con 8 GB.
- Reproducción multimedia sin degradación significativa.
- Ausencia de crecimiento anormal de memoria.

Son objetivos de ingeniería, no resultados garantizados.

No manipular métricas ni sacrificar seguridad.

## 28. PRUEBAS DE RESISTENCIA

Realizar sesiones prolongadas de navegación, apertura y cierre repetido de pestañas, descargas simultáneas, restauraciones, cambios de perfil, actualizaciones y pérdidas temporales de conexión.

Buscar fugas de memoria, bloqueos, procesos residuales, corrupción, pérdida de datos, carreras, errores de foco y defectos visuales.

Utilizar perfiles aislados y datos sintéticos.

## 29. SEGURIDAD NO NEGOCIABLE

Mantener y verificar:

- Sandbox Chromium.
- Site Isolation.
- AppContainer.
- Aislamiento de renderizadores.
- Validación TLS.
- Seguridad de páginas internas.
- Separación de perfiles.
- Seguridad de rutas.
- Protección de credenciales.

Auditar las interfaces privilegiadas entre páginas internas y código nativo.

Revisar dependencias, vulnerabilidades y estado de soporte de Chromium/CEF.

Cualquier regresión crítica bloquea la beta.

## 30. DISTRIBUCIÓN BETA

Generar:

- NORT.exe.
- NORT-Beta-Setup-x64.exe.
- NORT-Beta-Portable-x64.zip.
- SHA256SUMS.txt.
- README.txt.
- CHANGELOG.md.
- THIRD-PARTY-NOTICES.
- Informe de compatibilidad.

Ruta: `<Desktop>/NORT-Builds/0.20.0-beta.1`.

Validar instalación limpia, actualización desde 0.12 y 0.13, conservación de datos, desinstalación, portable y accesos directos.

Conservar versiones anteriores.

No desactivar Defender ni SmartScreen.

Documentar la ausencia de firma digital si continúa pendiente.

## 31. PREPARACIÓN COMERCIAL

Preparar:

- Guía de inicio.
- Requisitos.
- Funciones disponibles.
- Limitaciones.
- Política de privacidad preliminar.
- Procedimiento para informar errores.
- Guía de recuperación.
- Notas de versión.
- Matriz de compatibilidad.
- Concepto local de página web oficial.

No publicar la beta ni desplegar servicios sin autorización.

No asumir que la marca NORT está legalmente disponible.

## 32. ORGANIZACIÓN AUTÓNOMA

Crear BETA-MASTER-PLAN.md incorporando las 34 secciones completas de la misión.

Dividir el trabajo en fases:

A. Foundation: cerrar M013, estabilizar arquitectura y establecer benchmarks.

B. Performance: Feather 3.0, Instant Experience y GameSense 2.0.

C. Compatibility: Google, multimedia, permisos y funciones web.

D. Experience: diseño, bienvenida, perfiles, biblioteca, ajustes e idiomas.

E. Ecosystem: contraseñas, autocompletado, extensiones y prototipo Sync.

F. Release Engineering: seguridad, actualizaciones, pruebas prolongadas, instalador y documentación.

Cada fase debe producir avances recuperables.

Compilar, probar, realizar commits y subir cada bloque estable al repositorio privado.

Generar compilaciones intermedias utilizables.

Mantener un checkpoint exacto para continuar cuando se renueve la cuota.

No repetir investigaciones ni trabajo completado.

## 33. CRITERIOS DE ACEPTACIÓN

La beta requiere:

- Navegación estable.
- Interfaz profesional.
- Descargas funcionales.
- Perfiles aislados.
- Favoritos e historial.
- Restauración segura.
- Ajustes funcionales.
- Permisos web correctamente gestionados.
- Seguridad verificada.
- Instalación y actualización comprobadas.
- Compatibilidad suficiente para uso diario.
- Ausencia de regresiones críticas.
- Ausencia de pérdida de datos en pruebas.
- Benchmarks reproducibles.
- Limitaciones documentadas.

Las funciones opcionales inseguras deben permanecer deshabilitadas.

Si no se cumplen los requisitos obligatorios, etiquetar la compilación como Preview o Alpha, no Beta.

La primera beta será privada.

## 34. ENTREGA FINAL

Abrir PR privada sin fusionar.

Actualizar:

- DEVELOPMENT_STATUS.md.
- BETA-MASTER-PLAN.md.
- ARCHITECTURE.md.
- FEATHER-ENGINE.md.
- GOOGLE-ECOSYSTEM.md.
- SECURITY.md.
- COMPATIBILITY-MATRIX.md.
- BENCHMARKS-BETA.md.
- KNOWN-ISSUES.md.

Entregar funciones implementadas, comparativas, capturas reales, pruebas, problemas corregidos, limitaciones, riesgos, estado de fases, enlace de PR y rutas de instaladores.

Dejar abierta la última compilación validada.

## DIRECTIVA FINAL

Esta continuación completa la Misión 014.

Confirma que has recibido hasta la sección 34 y guarda inmediatamente el plan maestro completo dentro del repositorio para evitar futuras pérdidas por truncamiento o agotamiento de cuota.

No te limites a crear documentación: continúa implementando, compilando, probando y mejorando NORT.

Trabaja autónomamente y conserva cada avance.

Queremos construir un navegador excepcionalmente eficiente, rápido, seguro, elegante y compatible.

Continúa exactamente desde donde te encuentras.
