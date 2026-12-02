# NORT BROWSER — LIQUID EXPERIENCE & FEATHER ENGINE 3.0

## GRAN ACTUALIZACIÓN — MISIÓN 014

Objetivo: NORT 0.20.0 Beta.
Lema: More speed. Less waste.

Actúa como un equipo de ingeniería de máximo nivel especializado en Chromium, CEF, Rust, C++, optimización de sistemas, seguridad, arquitectura de navegadores y diseño UI/UX.

He probado personalmente NORT y he encontrado problemas importantes que impiden utilizarlo como sustituto de Chrome.

Quiero una actualización profunda que transforme NORT tanto internamente como visualmente.

Nuestros cuatro pilares principales son:

- Rendimiento extremo de RAM, CPU y GPU.
- Ecosistema Google y migración desde Chrome.
- Compatibilidad con extensiones y contraseñas.
- Nueva identidad visual NORT Liquid.

La eficiencia de CPU y RAM tiene prioridad sobre las mejoras estéticas.

## 1. CONTINUIDAD DEL PROYECTO

Proyecto:
<Desktop>/nova-browser

Repositorio privado:
ahgrxx-ship-it/nova-browser

PR #16.
Rama: mission-014/project-beta.

Lee BETA-MASTER-PLAN.md, DEVELOPMENT_STATUS.md, FEATHER-ENGINE.md, GOOGLE-ECOSYSTEM.md y los informes existentes.

Continúa desde el último checkpoint real.

Conserva todo el trabajo anterior y las funciones que ya funcionan.

Incorpora estas instrucciones al plan maestro.

No reinicies el proyecto ni repitas tareas completadas.

No modifiques main ni fusiones automáticamente las PR.

## 2. PRIORIDAD CRÍTICA — FEATHER CPU ENGINE 3.0

NORT ha alcanzado un 42,9% de CPU durante MotionMark y anteriormente mostró un consumo elevado de CPU reproduciendo vídeo en 4K.

No estoy satisfecho con esos resultados.

Nuestro objetivo es conseguir un consumo sostenido máximo del 15% de CPU en mi equipo durante el uso previsto, manteniendo una experiencia fluida y sin degradar la calidad de navegación.

Equipo de referencia:

- AMD Ryzen 5 3500.
- NVIDIA GTX 1650.
- 8/16 GB de RAM.
- SSD.
- Windows 11 x64.

Objetivos de CPU para el árbol completo de procesos de NORT:

- Reposo: 0–0,5%.
- Navegación ligera: 1–3%.
- Cinco pestañas normales: 2–5%.
- YouTube 1080p: 3–7%.
- YouTube 4K: 5–15%.
- Renderizado gráfico exigente: intentar acercarse al 15% sin sacrificar rendimiento.
- GameSense en segundo plano: 0–1%.

Estos valores son objetivos de ingeniería que deben investigarse y validarse, no cifras que deban manipularse.

### 2.1. Investigación profunda de CPU

Analiza y optimiza:

- CEF Message Loop.
- Planificación de hilos.
- Temporizadores innecesarios.
- Renderizadores Chromium.
- Composición gráfica.
- Skia.
- ANGLE.
- D3D11.
- Aceleración mediante GPU.
- Decodificación de vídeo por hardware.
- Repintados redundantes.
- Actividad de pestañas ocultas.
- Comunicación Rust/C++.
- Coste del propio Feather Engine.
- Operaciones bloqueantes.
- Servicios en segundo plano.
- Asignaciones y liberaciones de memoria.
- Consultas SQLite.
- Contención entre hilos.
- Inicializaciones redundantes.

Utiliza herramientas de perfilado reales, como ETW, WPR/WPA o Perfetto cuando estén disponibles.

Identifica qué procesos, hilos y funciones generan mayor consumo.

Investiga por qué NORT consume tanta CPU durante MotionMark y determina si existe trabajo redundante, una carga gráfica superior o una configuración incorrecta.

No optimices a ciegas.

### 2.2. Optimización gráfica y multimedia

Investigar y mejorar:

- Aceleración gráfica efectiva.
- GPU Video Decode.
- Composición gráfica.
- Canvas 2D.
- WebGL.
- Renderizado de pestañas ocultas.
- Uso de VRAM.
- Copias innecesarias entre CPU y GPU.
- Fotogramas perdidos.
- VP9.
- AV1.
- H.264.
- AAC.
- WebRTC.

Comprobar que NORT utiliza correctamente las capacidades de la GTX 1650.

No asumir que todos los códecs disponen de aceleración mediante hardware.

Investigar especialmente el consumo durante YouTube 1080p60 y 4K60.

Resolver las limitaciones multimedia mediante soluciones técnicas y legales.

### 2.3. Reglas de optimización

No imponer un límite artificial del 15% al proceso.

No reducir FPS, resolución, velocidad de JavaScript ni calidad gráfica para aparentar una mejora.

No trasladar indiscriminadamente toda la carga a la GPU.

No desactivar el sandbox ni otras protecciones de Chromium.

Los picos breves superiores al 15% son aceptables cuando sean necesarios.

Si una carga intensiva exige más del 15% de CPU de forma sostenida, documentar la causa, medir la eficiencia por unidad de trabajo y buscar optimizaciones reales.

Nuestro objetivo es ejecutar el mismo trabajo o más utilizando menos recursos.

## 3. FEATHER MEMORY ENGINE 3.0

No quiero que NORT ahorre RAM a cambio de consumir más CPU.

Optimizar ambos recursos simultáneamente.

Investigar y reducir:

- Consumo base del navegador.
- Recursos gráficos innecesarios.
- Cachés sobredimensionadas.
- Asignaciones redundantes.
- Duplicación de estructuras.
- Recursos retenidos.
- Fragmentación de memoria.
- Servicios innecesarios.
- Consumo de renderizadores.
- Fugas de memoria.

Perfeccionar Smart Tab Lifecycle:

- Restauración progresiva.
- Carga bajo demanda.
- Priorización de pestañas activas.
- Reducción de actividad en segundo plano.
- Congelación cuando exista soporte oficial.
- Descarga segura de pestañas elegibles.
- Recuperación rápida.
- Exclusiones inteligentes.
- Presupuestos adaptativos según la memoria disponible.

Proteger música, vídeos, videollamadas, documentos, formularios, descargas y trabajo sin guardar.

No considerar beforeunload como garantía suficiente.

No utilizar limpiadores artificiales de RAM.

No terminar renderizadores forzosamente.

No provocar paginación excesiva para aparentar menor consumo.

Mantener como objetivos orientativos:

- Home por debajo de 200 MB de memoria privada total cuando sea viable.
- Cinco pestañas ligeras por debajo de 400 MB cuando la carga lo permita.
- Entre un 25% y un 40% menos RAM que Chrome en escenarios equivalentes.
- Buena experiencia con 4 GB de RAM.
- Excelente experiencia con 8 GB.
- Ausencia de crecimiento anormal de memoria.

## 4. INSTANT EXPERIENCE

Quiero que NORT se sienta como una pluma.

Optimizar:

- Arranque frío y caliente.
- Aparición de Home.
- Primera navegación.
- Creación de pestañas.
- Cambio entre pestañas.
- Escritura en la barra de direcciones.
- Apertura de menús.
- Ajustes.
- Biblioteca.
- Descargas.
- Restauración.
- Cierre.

Investigar CreateBrowserSync y su impacto en el hilo de interfaz.

Evaluar alternativas asíncronas cuando exista soporte seguro y las mediciones lo justifiquen.

Eliminar operaciones bloqueantes e inicializaciones innecesarias.

Cargar componentes secundarios bajo demanda.

Intentar conseguir un arranque caliente inferior a un segundo hasta disponer de una interfaz realmente utilizable.

## 5. GAMESENSE 2.0

Mejorar el comportamiento de NORT mientras el usuario juega.

Implementar:

- Reducción de tareas secundarias.
- Suspensión de precargas.
- Menor frecuencia de monitorización.
- Optimización de pestañas elegibles.
- Políticas adaptativas.
- Protección de audio, descargas y documentos.
- Recuperación del comportamiento normal al desactivar el modo.

Investigar EcoQoS y mecanismos oficiales de eficiencia de Windows.

Mantener activación manual.

Evaluar detección automática de juegos mediante mecanismos no invasivos.

No modificar juegos, controladores, anticheat ni procesos externos.

## 6. BARRA DE DIRECCIONES INTELIGENTE — OMNIBOX

Actualmente, cuando escribo "chrome extensions" en la barra de direcciones, NORT intenta navegar a chrome%20extensions y devuelve DNS_PROBE_FINISHED_NXDOMAIN.

Esto debe corregirse inmediatamente.

Implementar una Omnibox completa que distinga correctamente:

- URLs.
- Dominios.
- Direcciones IP.
- Localhost.
- Consultas de búsqueda.
- Palabras individuales.
- Frases con espacios.
- Texto con caracteres especiales.
- Direcciones internas autorizadas.

Si escribo "youtube", "chrome extensions" u "ordenadores baratos", debe buscar en el motor configurado.

Google debe ser el buscador predeterminado de los perfiles nuevos, respetando las preferencias existentes.

Permitir cambiar el buscador.

Añadir:

- Sugerencias locales.
- Favoritos.
- Historial.
- Autocompletado.
- Selección mediante teclado.
- Ctrl+L.
- Navegación directa.
- Búsqueda inmediata.

Las sugerencias remotas deben ser opcionales.

Implementar pruebas Rust para entradas normales, ambiguas y maliciosas.

No solucionar el problema mediante un parche específico para una única búsqueda.

## 7. GOOGLE ECOSYSTEM 4.0

Esta es una de las prioridades principales del proyecto.

Quiero que una persona procedente de Chrome pueda utilizar NORT sin sentir que ha perdido su ecosistema habitual.

### 7.1. Autenticación Google

Conseguir la máxima compatibilidad posible con el inicio de sesión legítimo en Google.

Investigar y corregir:

- Redirecciones.
- Ventanas emergentes.
- Permisos.
- Cookies.
- Almacenamiento web.
- Autenticación multifactor.
- Persistencia.
- Cierre y reapertura.
- Cambio de perfil.
- Actualizaciones.

No considerar suficiente que aparezca la pantalla de login.

Preparar un procedimiento manual para que el propietario pueda iniciar sesión con su cuenta y comprobar su funcionamiento.

No solicitar contraseñas de Google mediante interfaces propias.

No extraer cookies, credenciales ni tokens de Chrome.

No falsificar la identidad del navegador para eludir restricciones.

### 7.2. Compatibilidad con servicios

Validar:

- Google Search.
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

Comprobar funciones reales:

- Edición de documentos.
- Subida de archivos.
- Descargas.
- Audio y vídeo.
- Videollamadas.
- Permisos.
- Autenticación.
- Persistencia.

Crear una matriz de compatibilidad que indique qué funciona, qué funciona parcialmente y qué está bloqueado.

### 7.3. Persistencia y perfiles

Conseguir que las sesiones legítimas de Google se mantengan después de cerrar, reiniciar y actualizar NORT, conforme a las políticas del proveedor.

Mantener separación completa entre perfiles.

No mezclar cookies, historial, almacenamiento ni credenciales.

Permitir varios perfiles independientes con cuentas diferentes.

### 7.4. Investigación de CEF

Investigar si las limitaciones actuales de CEF Alloy impiden alcanzar nuestros objetivos.

Evaluar CEF Chrome Runtime/Chrome-style.

Crear un prototipo aislado cuando pueda aportar ventajas en:

- Autenticación Google.
- Extensiones.
- Contraseñas.
- Compatibilidad multimedia.
- Permisos.
- Funciones nativas.

Comparar rendimiento, seguridad, compatibilidad y costes de mantenimiento.

Si una alternativa es claramente superior, preparar una migración incremental y reversible.

No cambiar toda la arquitectura sin evidencias.

## 8. CHROME MIGRATION ENGINE

Llevo aproximadamente cuatro meses utilizando Chrome.

Tengo contraseñas, cuentas, extensiones, historial, favoritos y preferencias.

Quiero instalar NORT y trasladar mi entorno de navegación con el menor esfuerzo posible.

Implementar un asistente profesional llamado "Importar desde Chrome".

Detectar perfiles disponibles mediante mecanismos compatibles y autorizados.

Permitir seleccionar:

- Favoritos.
- Carpetas.
- Historial.
- Preferencias compatibles.
- Motores de búsqueda.
- Pestañas exportables.
- Contraseñas mediante importación autorizada y segura.
- Inventario de extensiones para su reinstalación.

Mostrar una vista previa con:

- Cantidad de elementos.
- Categorías disponibles.
- Conflictos.
- Duplicados.
- Elementos incompatibles.

Permitir importar únicamente las categorías seleccionadas.

No modificar los datos originales de Chrome.

No copiar indiscriminadamente el directorio completo del perfil, cookies, tokens ni almacenes protegidos.

### 8.1. Sincronización

Investigar alternativas oficiales para recuperar información asociada a Google.

Diferenciar claramente:

- Inicio de sesión en servicios Google.
- Persistencia local.
- Migración.
- Chrome Sync.
- APIs públicas autorizadas.
- NORT Sync.

Si Chrome Sync está restringido, desarrollar la mejor alternativa legítima posible.

Investigar una arquitectura propia para sincronizar favoritos, preferencias y pestañas entre dispositivos.

Evaluar el uso legítimo de Google como proveedor de identidad para NORT Sync.

No confundir iniciar sesión en Google con obtener acceso a Chrome Sync.

No contratar infraestructura de pago.

El objetivo es una experiencia de transición sencilla, similar a la de un navegador comercial.

## 9. EXTENSIONS ENGINE

Actualmente puedo visitar Chrome Web Store, pero aparece un mensaje que indica que debo cambiar a Chrome para instalar extensiones.

Quiero solucionar esta limitación.

Investigar la arquitectura CEF actual y evaluar Chrome Runtime/Chrome-style.

Crear un prototipo aislado y funcional de compatibilidad con extensiones.

Comprobar:

- Instalación legítima.
- Manifest V3.
- Content scripts.
- Service workers.
- Permisos.
- Storage.
- Mensajería.
- Acciones.
- Popups.
- Declarative Net Request.

Probar primero una extensión sintética y después AdGuard u otra extensión legítima compatible mediante canales autorizados.

Crear una página nort://extensions y un botón de extensiones integrado en la barra de navegación.

Permitir:

- Instalar extensiones compatibles.
- Habilitar.
- Deshabilitar.
- Configurar.
- Eliminar.
- Consultar permisos.
- Consultar información de la extensión.

Investigar la compatibilidad real con Chrome Web Store sin falsear la identidad del navegador ni eludir restricciones.

Si la arquitectura actual impide conseguirlo, realizar una propuesta de migración incremental respaldada por pruebas reales.

No considerar terminada esta función simplemente porque la página de Chrome Web Store carga correctamente.

## 10. PASSWORD MANAGER

Implementar un gestor de contraseñas seguro cuando la arquitectura lo permita.

Incluir:

- Almacenamiento protegido mediante mecanismos oficiales de Windows.
- Separación entre perfiles.
- Autocompletado vinculado al origen legítimo.
- Confirmación para mostrar contraseñas.
- Importación autorizada.
- Búsqueda.
- Edición.
- Eliminación.
- Gestión de credenciales.

No almacenar contraseñas en texto plano.

No utilizar criptografía casera.

No extraer almacenes protegidos de otros navegadores.

Utilizar credenciales sintéticas durante las pruebas.

Mantener la función deshabilitada si no supera la revisión de seguridad.

## 11. NORT LIQUID DESIGN SYSTEM

Las imágenes adjuntas representan la nueva dirección visual del navegador.

Quiero abandonar la apariencia actual de prototipo y conseguir un producto premium.

Combinar:

- Liquid Glass.
- Glassmorphism ligero.
- Superficies negras y azul oscuro.
- Degradados elegantes.
- Cristal translúcido.
- Bordes suaves.
- Iconos blancos redondeados.
- Minimalismo premium.
- Profundidad visual.
- Tipografía moderna.

Utilizar las referencias de Iconsax y Onyx Icons como inspiración estética.

Emplear recursos originales o con licencias compatibles.

No copiar marcas, interfaces completas ni recursos propietarios.

### Paleta orientativa

- Negro principal: #090A0D.
- Superficie: #15161D.
- Cristal: #20232E.
- Azul profundo: #10184D.
- Acento azul: #5268D9.
- Texto: #F5F6FA.
- Secundario: #9699AD.

Mantener la brújula original de NORT.

### Rediseñar completamente

- Barra de pestañas.
- Omnibox.
- Menú principal.
- Panel de extensiones.
- Perfil.
- Descargas.
- Ajustes.
- Biblioteca.
- Feather Control Center.
- Página de bienvenida.
- Asistente de migración.
- NORT Home.

El menú actual es demasiado básico y puede quedar fuera de los límites visibles de la ventana.

Sustituirlo por un panel moderno, correctamente posicionado y adaptable al tamaño de la ventana y al DPI.

Eliminar controles visualmente anticuados de las interfaces propias.

Añadir iconos vectoriales consistentes y microinteracciones discretas.

Crear un sistema de componentes reutilizables.

Quiero que todas las pantallas compartan la misma identidad visual.

### Rendimiento del diseño

IMPORTANTE: el efecto Liquid Glass no debe destruir nuestra ventaja de rendimiento.

Utilizar:

- Degradados estáticos.
- Composición eficiente.
- Transparencia nativa cuando sea compatible.
- Efectos limitados.
- Recursos vectoriales ligeros.
- Repintados bajo demanda.

Evitar:

- Animaciones permanentes.
- Partículas.
- Fondos animados.
- Desenfoques recalculados constantemente.
- Dependencias pesadas.
- Electron.
- Consumo innecesario de CPU y GPU.

Implementar un modo visual ligero para equipos de pocos recursos.

El diseño debe parecer avanzado sin necesitar recursos excesivos.

## 12. FEATHER CONTROL CENTER 3.0

Rediseñar el panel de rendimiento utilizando NORT Liquid.

Mostrar información real:

- RAM total.
- Memoria privada.
- CPU.
- GPU cuando pueda medirse correctamente.
- Procesos.
- Presión de memoria.
- Pestañas cargadas.
- Pestañas pendientes.
- Pestañas descargadas.
- Pestañas protegidas.
- Estado de GameSense.

Incluir perfiles:

- Equilibrado.
- Ahorro.
- Máxima fluidez.
- Gaming.

No inventar estadísticas de consumo por pestaña cuando varios sitios compartan procesos.

El propio Feather Control Center debe consumir recursos mínimos.

## 13. BENCHMARK LAB — COMPARACIÓN JUSTA

He realizado pruebas preliminares comparando NORT con Chrome.

Resultados:

Speedometer 3.0:
- NORT: 14.4.
- Chrome: 10.8.

JetStream 2.2:
- NORT: 240.481.
- Chrome: 216.196.

WebGL Aquarium con 30.000 peces:
- NORT: 37 FPS.
- Chrome: 39 FPS.

RAM en Aquarium:
- NORT: 295.7 MB.
- Chrome: 1050.9 MB.

CPU en Aquarium:
- NORT: 30.7%.
- Chrome: 31.4%.

MotionMark, primera captura:
- NORT: 28.4% de CPU.
- Chrome: 14.2%.

MotionMark, segunda captura:
- NORT: 42.9% de CPU.
- Chrome: 34.7%.

Estos resultados son preliminares.

Chrome tiene cuatro meses de uso, extensiones y datos personales, mientras que NORT está prácticamente vacío.

Además, ambos navegadores ejecutaban pruebas simultáneamente.

Esto puede alterar los resultados.

### Realizar tres tipos de comparaciones

A. Chrome limpio contra NORT limpio.

B. Chrome y NORT con perfiles de prueba equivalentes, historial, favoritos y extensiones compatibles.

C. Comparación de uso real, documentando las diferencias.

No utilizar credenciales personales para automatizar las pruebas.

### Pruebas obligatorias

- Speedometer 3.0.
- JetStream 2.2.
- MotionMark 1.3.
- WebGL Aquarium.
- YouTube 1080p60.
- YouTube 4K60.
- Home.
- Una pestaña.
- Cinco pestañas.
- Diez pestañas.
- Veinte pestañas.
- Reposo.
- Arranque.
- Segundo plano.
- GameSense.
- Restauración de sesiones.
- Sesiones prolongadas.

Ejecutar cada navegador por separado.

Utilizar las mismas condiciones, resolución, contenido y configuraciones equivalentes.

Realizar tres repeticiones cuando sea viable.

### Métricas

Medir todo el árbol de procesos:

- CPU media.
- CPU máxima.
- Percentil 95 de CPU.
- Tiempo acumulado de CPU.
- CPU por unidad de trabajo.
- RAM privada.
- Working set.
- Memoria comprometida.
- GPU.
- VRAM cuando sea medible.
- FPS.
- Fotogramas perdidos.
- Latencia.
- Tiempo de arranque.
- Actividad de disco.
- Estabilidad.

Conservar todos los resultados, incluidos los desfavorables.

No comparar pestañas descargadas con páginas completamente cargadas como si fueran cargas equivalentes.

Quiero conservar o mejorar las puntuaciones actuales mientras reducimos significativamente el consumo de CPU y RAM.

Queremos mantener nuestra ventaja incluso después de incorporar extensiones, perfiles y funciones adicionales.

## 14. SEGURIDAD NO NEGOCIABLE

Mantener y verificar:

- Chromium Sandbox.
- Site Isolation.
- AppContainer.
- Aislamiento de renderizadores.
- Aislamiento de perfiles.
- Validación TLS.
- Protección de credenciales.
- Seguridad de descargas.
- Seguridad de páginas internas.

Revisar el estado de los parches de seguridad de Chromium y CEF.

No desactivar protecciones para mejorar benchmarks.

No incorporar dependencias inseguras ni componentes sin las licencias necesarias.

## 15. ORDEN DE EJECUCIÓN

Organiza el trabajo de la siguiente manera:

P0 — Corrección de Omnibox, perfilado de CPU y revisión de seguridad.

P1 — Feather CPU Engine 3.0, optimización de RAM, GPU, arranque y GameSense.

P2 — Google Ecosystem, autenticación, persistencia y Chrome Migration.

P3 — Compatibilidad con extensiones y gestor de contraseñas.

P4 — Rediseño integral NORT Liquid.

P5 — Benchmarks finales, corrección de regresiones y entrega.

Distribución orientativa del esfuerzo:

- Rendimiento: 50%.
- Google y migración: 30%.
- Extensiones y contraseñas: 10%.
- Diseño: 10%.

Trabaja de manera autónoma.

Aprovecha tareas independientes y ejecución paralela cuando sea seguro.

No gastes toda la cuota redactando informes o repitiendo investigaciones.

No detengas todo el desarrollo por una función bloqueada.

Si existe una limitación técnica externa, documenta las alternativas y continúa con otras tareas.

Implementa, compila, prueba, mide y corrige.

Utiliza las skills existentes del proyecto.

Guarda cada bloque estable mediante commits.

Sube los avances a la PR privada #16.

Actualiza el plan maestro y deja checkpoints para continuar si se agota la cuota.

## 16. ENTREGA OBLIGATORIA

Resuelve la limitación de almacenamiento de artefactos de GitHub mediante compilación local cuando sea viable.

No contratar almacenamiento ni borrar artefactos existentes sin autorización.

Generar:

- NORT.exe.
- NORT-Setup-x64.exe.
- NORT-Portable-x64.zip.
- SHA256SUMS.txt.

Guardar la compilación en una carpeta versionada dentro de:

<Desktop>/NORT-Builds

Conservar las versiones anteriores.

Comprobar:

- Instalación.
- Actualización.
- Persistencia.
- Búsquedas.
- Migración.
- Compatibilidad Google.
- Extensiones.
- Contraseñas cuando estén habilitadas.
- Rendimiento.
- Estabilidad.
- Cierre.

Entregar capturas reales de la nueva interfaz.

Entregar una tabla comparativa de CPU, RAM y rendimiento frente a Chrome.

Indicar qué funciones están terminadas, cuáles son experimentales y cuáles continúan bloqueadas.

No declarar una Beta completa hasta superar los criterios obligatorios del plan maestro.

Dejar abierto el último navegador validado para que pueda probarlo.

## DIRECTIVA FINAL

Quiero que esta sea una de las actualizaciones más importantes de NORT.

No quiero un navegador que consuma menos RAM simplemente porque tiene menos funciones.

Quiero un navegador capaz de ofrecer una experiencia comparable a Chrome, pero utilizando los recursos de forma mucho más eficiente.

Nuestro objetivo es:

- Consumo sostenido de CPU inferior al 15% en los escenarios previstos.
- RAM significativamente inferior a Chrome bajo condiciones equivalentes.
- Arranque y navegación extremadamente fluidos.
- Ecosistema Google funcional.
- Migración sencilla desde Chrome.
- Extensiones compatibles.
- Contraseñas seguras.
- Diseño Liquid Glass premium.
- Seguridad y estabilidad reales.

No sacrifiques rendimiento por diseño ni seguridad por rendimiento.

No simules funcionalidades ni manipules resultados.

Quiero que NORT deje de parecer un prototipo y empiece a sentirse como un verdadero sustituto de Chrome.

More speed. Less waste.

Comienza ahora y continúa autónomamente.