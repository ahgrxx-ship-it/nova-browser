# NORT BROWSER — PERFORMANCE & GOOGLE ECOSYSTEM
## Gran actualización de la Misión 014
Objetivo: NORT 0.20.0 Beta
More speed. Less waste.

Actúa como un equipo de ingeniería de máximo nivel especializado en Chromium, CEF, Rust, C++, optimización de sistemas, arquitectura de navegadores y diseño de productos comerciales.

Nuestra prioridad absoluta es convertir NORT en un navegador excepcionalmente rápido, ligero y fluido, con una experiencia de Google lo más completa posible.

No queremos simplemente otro navegador basado en Chromium. Queremos competir mediante una gestión de recursos superior.

## 1. CONTINUIDAD

Proyecto:
<Desktop>/nova-browser

Repositorio privado:
ahgrxx-ship-it/nova-browser

PR #16.
Rama: mission-014/project-beta.
Último checkpoint conocido: f5a2e03.

Lee BETA-MASTER-PLAN.md y los informes existentes.

Conserva todos los avances anteriores.

Esta actualización se concentra exclusivamente en cuatro pilares:

- Rendimiento extremo: 50% del esfuerzo.
- Ecosistema Google: 30%.
- Rediseño profesional: 10%.
- Extensiones y contraseñas: 10%.

Estas proporciones son orientativas.

No dediques esta sesión a funciones secundarias ajenas a estos objetivos.

No modifiques main ni fusiones automáticamente las PR.

## 2. FEATHER ENGINE 3.0 — RENDIMIENTO EXTREMO

Esta es la prioridad principal.

Analiza profundamente el consumo actual de NORT e identifica los verdaderos cuellos de botella.

Equipo de referencia:

- Ryzen 5 3500.
- NVIDIA GTX 1650.
- 8/16 GB de RAM.
- SSD.
- Windows 11 x64.

Optimizar también para ordenadores con 4 GB de RAM.

### 2.1. Optimización de memoria RAM

Investigar y reducir:

- Consumo base del navegador.
- Consumo de renderizadores.
- Recursos gráficos innecesarios.
- Cachés sobredimensionadas.
- Asignaciones redundantes.
- Duplicación de estructuras.
- Fragmentación de memoria.
- Recursos retenidos tras cerrar pestañas.
- Servicios inicializados innecesariamente.
- Crecimiento de memoria durante sesiones prolongadas.

Utilizar las capacidades oficiales de Chromium, CEF, Rust y Windows.

Evaluar presupuestos adaptativos de memoria según los recursos disponibles.

No imponer límites artificiales que provoquen cierres, bloqueos o paginación excesiva.

No utilizar limpiadores de RAM que únicamente reduzcan el working set sin mejorar el consumo real.

### 2.2. Smart Tab Lifecycle 3.0

Perfeccionar el sistema de pestañas inteligentes.

NORT debe ser capaz de mantener muchas pestañas abiertas sin cargar innecesariamente todas sus páginas.

Implementar o mejorar:

- Restauración progresiva.
- Carga bajo demanda.
- Priorización de la pestaña activa.
- Reducción de actividad en segundo plano.
- Congelación cuando exista soporte oficial.
- Descarga segura de vistas elegibles.
- Recuperación rápida.
- Protección contra ciclos repetitivos de descarga y restauración.
- Exclusiones inteligentes.

Proteger música, vídeos, videollamadas, documentos, formularios, descargas y trabajo sin guardar.

No considerar beforeunload como garantía suficiente.

Si no existen señales fiables para descartar automáticamente una página, mantener una política conservadora con autorización explícita.

Nunca sacrificar datos del usuario para ahorrar memoria.

### 2.3. Optimización avanzada de CPU

Analizar mediante herramientas de perfilado:

- Hilo principal.
- Hilos secundarios.
- Temporizadores.
- Repintados.
- Consultas SQLite.
- Comunicación entre Rust y C++.
- Procesos de Chromium.
- Actividad en segundo plano.
- Contención entre hilos.
- Operaciones redundantes.

Reducir al mínimo la actividad cuando el navegador está inactivo.

Implementar muestreo adaptativo y ejecución bajo demanda.

Evitar bucles de monitorización constantes.

Evaluar EcoQoS y mecanismos oficiales de eficiencia de Windows únicamente donde aporten beneficios reales.

No modificar procesos externos ni configuraciones globales del sistema.

### 2.4. Optimización GPU y multimedia

Investigar por qué NORT puede consumir más CPU que Chrome reproduciendo vídeo.

Comprobar:

- Aceleración gráfica efectiva.
- Decodificación de vídeo mediante hardware.
- GPU Video Decode.
- Composición gráfica.
- Renderizado de pestañas ocultas.
- Uso de VRAM.
- Copias innecesarias entre CPU y GPU.
- Fotogramas perdidos.
- VP9, AV1, H.264 y AAC.
- WebRTC.

Aprovechar correctamente la GTX 1650 y las gráficas integradas compatibles.

No asumir que todos los códecs disponen de aceleración en todos los equipos.

Resolver las limitaciones de H.264/AAC si existe una solución técnica y legal viable.

No distribuir componentes sin las licencias necesarias.

No desactivar el sandbox de GPU ni eludir DRM.

### 2.5. Instant Experience 3.0

Quiero que NORT se sienta instantáneo.

Optimizar:

- Inicio del navegador.
- Aparición de la interfaz.
- Primera navegación.
- Creación de pestañas.
- Cambio entre pestañas.
- Barra de direcciones.
- Menús.
- Ajustes.
- Favoritos.
- Historial.
- Restauración de sesiones.
- Cierre.

Cargar componentes secundarios únicamente cuando se necesiten.

Investigar el uso de CreateBrowserSync en el hilo de interfaz y evaluar una alternativa asíncrona si las mediciones justifican el cambio.

Evitar inicializaciones duplicadas, operaciones bloqueantes y animaciones pesadas.

No mostrar una ventana aparentemente preparada cuando todavía no responde.

### 2.6. GameSense 2.0

Mejorar el modo gaming para que NORT interfiera lo mínimo posible mientras el usuario juega.

- Reducir tareas secundarias.
- Evitar precargas.
- Reducir frecuencia de monitorización.
- Priorizar ahorro de recursos.
- Optimizar pestañas elegibles.
- Mantener música, audio y descargas.
- Proteger trabajo importante.

Investigar detección automática no invasiva mediante mecanismos oficiales de Windows.

Mantener activación manual.

No modificar juegos, controladores, anticheat ni procesos externos.

### 2.7. Feather Control Center

Mejorar el panel de rendimiento con información real:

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

Mantener perfiles Equilibrado, Ahorro, Fluidez y Gaming.

No inventar estadísticas de consumo por pestaña.

El propio panel debe ser extremadamente ligero.

## 3. GOOGLE ECOSYSTEM 4.0

Esta es la segunda prioridad principal.

Quiero que un usuario procedente de Chrome pueda utilizar NORT sin sentir que ha perdido su ecosistema habitual.

### 3.1. Investigación del motor

Investigar profundamente las limitaciones actuales de CEF Alloy.

Evaluar:

- CEF Chrome Runtime.
- Autenticación Google.
- Compatibilidad con extensiones.
- Gestor de contraseñas.
- Códecs multimedia.
- WebRTC.
- Permisos.
- APIs públicas de Chromium.

Si Chrome Runtime ofrece ventajas significativas, crear un prototipo aislado y compararlo con la arquitectura actual.

Medir rendimiento, seguridad, compatibilidad y costes de mantenimiento.

No cambiar todo el motor sin pruebas que justifiquen la decisión.

### 3.2. Autenticación Google

Conseguir la máxima compatibilidad posible con el inicio de sesión legítimo en Google.

Comprobar:

- Google Accounts.
- Inicio de sesión.
- MFA.
- Redirecciones.
- Ventanas emergentes.
- Cookies.
- Almacenamiento web.
- Persistencia.
- Cierre y reapertura.
- Cambio de perfil.
- Actualización del navegador.

Si Google rechaza el inicio de sesión, investigar la causa concreta y las alternativas oficiales.

No limitarse a comprobar que aparece la pantalla de login.

Preparar un procedimiento manual para que el propietario pueda iniciar sesión de forma segura.

No extraer cookies ni credenciales de Chrome.

No falsificar la identidad del navegador para eludir restricciones de Google.

No solicitar contraseñas de Google mediante interfaces propias de NORT.

### 3.3. Compatibilidad con servicios

Validar de manera individual:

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

Comprobar funciones reales, no solamente que las páginas cargan.

Probar edición de documentos, subida de archivos, descargas, reproducción multimedia, ventanas emergentes y permisos.

Utilizar cuentas de prueba autorizadas cuando sea necesario.

Documentar qué funciona, qué funciona parcialmente y qué está bloqueado.

### 3.4. Persistencia de cuentas

Conseguir que las sesiones legítimas permanezcan después de cerrar, reiniciar y actualizar NORT, respetando la expiración y las políticas de Google.

Mantener aislamiento completo entre perfiles.

Permitir múltiples perfiles independientes con cuentas diferentes.

No mezclar cookies, historial, credenciales ni almacenamiento.

### 3.5. Migración desde Chrome

Crear un asistente de migración avanzado.

Investigar mecanismos autorizados para importar:

- Favoritos.
- Carpetas.
- Historial.
- Preferencias compatibles.
- Motores de búsqueda.
- Contraseñas mediante exportación autorizada y almacenamiento seguro.

Permitir elegir categorías y previsualizar los datos.

No modificar los archivos originales.

No acceder directamente a almacenes protegidos ni importar sesiones de autenticación.

El objetivo es reducir al máximo el esfuerzo necesario para cambiar de Chrome a NORT.

### 3.6. Sincronización

Investigar las posibilidades reales de sincronización mediante APIs públicas y autorizadas.

Diferenciar:

- Inicio de sesión web en Google.
- Persistencia local.
- Migración.
- Sincronización mediante APIs públicas.
- Chrome Sync.
- NORT Sync.

Chrome Sync utiliza servicios restringidos. No prometer acceso sin autorización real.

Si no es posible utilizar Chrome Sync, diseñar una alternativa propia que permita sincronizar favoritos, preferencias y pestañas entre dispositivos.

Evaluar el uso legítimo de una cuenta Google como identidad para NORT Sync, sin confundirlo con Chrome Sync.

No contratar infraestructura ni servicios de pago.

No presentar funciones de sincronización como operativas hasta que estén realmente implementadas y verificadas.

## 4. REDISEÑO PROFESIONAL

Realizar una mejora visual significativa.

Mantener la identidad Slate y la brújula original.

Paleta:

- Fondo: #101118.
- Superficies: #1E2130.
- Selección: #303445.
- Texto: #F5F6FA.
- Secundario: #9A9EAF.
- Bordes: #363A4C.

Perfeccionar:

- Barra de pestañas.
- Barra de direcciones.
- Menús.
- Panel de perfiles.
- Bienvenida.
- Home.
- Ajustes.
- Feather Control Center.
- Favoritos.
- Historial.
- Descargas.

Crear componentes reutilizables con tipografía, iconos, espaciado y estados visuales coherentes.

Eliminar interfaces propias que parezcan diálogos antiguos de Windows.

Mantener un diseño minimalista, elegante y ligero.

No añadir Electron ni frameworks pesados.

Revisar capturas reales y corregir defectos visuales antes de entregar.

El diseño nunca debe empeorar significativamente el rendimiento.

## 5. EXTENSIONES Y CONTRASEÑAS

### Extensiones

Investigar compatibilidad real con Manifest V3 y APIs de Chromium.

Evaluar CEF Alloy y Chrome Runtime.

Probar:

- Content scripts.
- Service workers.
- Storage.
- Permisos.
- Mensajería.
- Acciones.
- Ventanas emergentes.

Implementar un administrador de extensiones cuando exista soporte funcional.

Utilizar extensiones benignas de prueba.

No prometer compatibilidad con Chrome Web Store sin demostrarla.

### Contraseñas

Implementar un gestor seguro si la arquitectura lo permite.

Requisitos:

- Cifrado mediante mecanismos oficiales de Windows.
- Separación entre perfiles.
- Autocompletado vinculado al origen legítimo.
- Confirmación para mostrar credenciales.
- Importación autorizada.
- Gestión y eliminación.

No almacenar contraseñas en texto plano.

No utilizar criptografía casera.

No extraer almacenes protegidos.

Realizar pruebas con credenciales sintéticas.

Mantener la función deshabilitada si no supera la revisión de seguridad.

## 6. BENCHMARK LAB

Quiero resultados medibles, no afirmaciones subjetivas.

Comparar:

- NORT 0.12.
- NORT 0.13.
- NORT actual.
- Google Chrome.

Utilizar perfiles de prueba equivalentes.

Realizar pruebas con:

- Home.
- Una pestaña.
- Cinco pestañas cargadas.
- Diez pestañas cargadas.
- Veinte pestañas cargadas.
- Veinte pestañas optimizadas.
- Cincuenta pestañas pendientes.
- YouTube 1080p60.
- YouTube 4K60.
- Reposo.
- Segundo plano.
- GameSense.
- Restauración.
- Arranque frío y caliente.

Medir todo el árbol de procesos.

Registrar:

- RAM privada.
- Working set.
- Memoria comprometida.
- CPU.
- GPU.
- VRAM cuando sea medible.
- Actividad de disco.
- Latencia.
- Tiempo de arranque.
- Fotogramas perdidos.
- Tiempo de recuperación.

Realizar tres repeticiones cuando sea viable.

Conservar resultados desfavorables.

No comparar páginas descargadas de NORT con páginas activas de Chrome como si fueran cargas equivalentes.

## 7. OBJETIVOS DE INGENIERÍA

Investigar cómo acercarnos a:

- Home con menos de 200 MB de memoria privada total.
- Navegación ligera con cinco pestañas por debajo de 400 MB cuando la carga lo permita.
- Entre 25% y 40% menos RAM que Chrome en escenarios equivalentes.
- CPU en reposo inferior al 0,5%.
- Arranque caliente inferior a un segundo.
- Cambio entre pestañas cargadas prácticamente inmediato.
- Buena experiencia en equipos con 4 GB de RAM.
- Reproducción multimedia eficiente.
- Ausencia de fugas de memoria.

Son objetivos ambiciosos de investigación, no límites obligatorios ni resultados garantizados.

Si Chromium impone un consumo base superior, identificarlo y documentarlo.

No sacrificar compatibilidad, estabilidad, calidad multimedia ni seguridad para alcanzar cifras.

## 8. SEGURIDAD Y ARQUITECTURA

Revisar los parches de seguridad disponibles para la versión de CEF/Chromium utilizada.

Mantener:

- Sandbox.
- Site Isolation.
- AppContainer.
- Validación TLS.
- Aislamiento de perfiles.
- Seguridad de descargas.
- Protección de credenciales.
- Aislamiento de interfaces internas.

Utilizar Rust donde aporte beneficios reales de seguridad, concurrencia o gestión de recursos.

No reescribir componentes funcionales únicamente por cambiar de lenguaje.

No desactivar protecciones para mejorar benchmarks.

## 9. EJECUCIÓN AUTÓNOMA

Orden de trabajo:

P0: recuperar la compilación local y revisar seguridad del motor.

P1: optimización profunda de RAM, CPU, GPU, arranque y pestañas.

P2: autenticación Google, compatibilidad, persistencia y migración.

P3: rediseño profesional.

P4: extensiones y contraseñas.

Trabaja de manera autónoma.

No gastes toda la sesión investigando o redactando informes.

Implementa, mide, corrige y vuelve a medir.

Utiliza las skills existentes del proyecto.

Conserva cada bloque estable mediante commits y pruebas.

Sube avances a la PR privada #16.

Actualiza BETA-MASTER-PLAN.md con los checkpoints.

Si se agota la cuota, deja un punto exacto de continuación.

No reinicies tareas ya completadas.

## 10. ENTREGA REAL

Resolver la limitación de artefactos de GitHub mediante compilación y empaquetado local cuando sea viable.

No contratar almacenamiento ni borrar artefactos existentes sin autorización.

Generar:

- NORT.exe.
- NORT-Setup-x64.exe.
- NORT-Portable-x64.zip.
- SHA256SUMS.txt.

Guardar la compilación en una carpeta versionada dentro de:

<Desktop>/NORT-Builds

Conservar las versiones anteriores.

Comprobar instalación, actualización, persistencia y cierre.

Entregar capturas reales, benchmarks, compatibilidad Google, funciones implementadas y limitaciones.

Dejar abierto el navegador actualizado para que pueda probarlo.

No declarar Beta hasta superar los criterios obligatorios del plan maestro.

## DIRECTIVA FINAL

Quiero que esta actualización se note desde el primer segundo.

NORT debe sentirse como una pluma, pero funcionar como un navegador de primera categoría.

Prioriza rendimiento real y ecosistema Google por encima de cualquier función secundaria.

Investiga las limitaciones técnicas, encuentra soluciones legítimas y no te conformes con mejoras superficiales.

El objetivo es construir una ventaja competitiva real.

Empieza ahora.