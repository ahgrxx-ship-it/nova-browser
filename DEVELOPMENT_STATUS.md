# Estado de desarrollo de NORT Browser

Actualizado el 30 de noviembre de 2026.

## Preview 3 · sugerencias locales · Beta bloqueada

Omnibox incluye una lista nativa con hasta ocho resultados deduplicados de
favoritos e historial recientes. Rust consulta solo los últimos 256 favoritos y
512 visitas, con parámetros literales y sin escrituras. Hay una pausa de 150 ms
tras editar y como máximo una petición en curso y una consulta más reciente
pendiente. No hay sugerencias remotas ni puente privilegiado para páginas web.
La UI descarta respuestas antiguas y conserva la validación Rust/CEF al aceptar.
El texto del campo ahora indica búsqueda y URL.

Prueba real del candidato: navegación HTTPS, favorito, una única sugerencia pese
a existir también la visita, selección con flecha y apertura con Enter. El
propietario empezó a interactuar con esa ventana; se conservaron sus pestañas y
se detuvieron las entradas automáticas. Escape, ratón, cambios rápidos de consulta,
ventana pequeña/DPI y Ctrl+L desde contenido externo quedan pendientes de una
comprobación controlada. No se atribuye una regresión sin reproducirla con control
de la entrada manual. Rust: fmt/check, 24 pruebas núcleo + 31 puente aprobadas;
compilación C++ y dos CTest aprobados.

Paquetes Preview 3 sin firma generados en `<Desktop>/NORT-Builds/0.20.0-preview.3`:
instalador, portable, README, SHA256SUMS y carpeta Portable. Metadatos EXE/DLL
0.20.0.3 verificados y ambos hashes de paquetes comprobados. Se enlazó en una
carpeta nueva reutilizando los objetos ya compilados y el CEF fijado, sin sustituir
el binario abierto por el propietario. Preview 1 y 2 se conservan. La actualización
completa de Preview 3 aún no está validada.

El portable Preview 3 abrió realmente NORT Home con un perfil de prueba nuevo y
queda abierto. La captura inicial estaba tapada por otra ventana NORT; se conserva
como `occluded-preview3-capture.png` y no cuenta como evidencia visual de Preview 3.
La captura de sugerencias corresponde al candidato anterior al cambio de versión,
probado antes de la interacción manual. El instalador Preview 2 se abrió y se
canceló antes de instalar; su captura no acredita una instalación Preview 3.

**Resultado remoto 19a758a:** Rust 46326957628 pasó. Windows 46326957619 pasó la
compilación, 29 pruebas MSVC, dos CTest, HTTPS/AppContainer/limpieza temporal,
20 pendientes, cola serial y deduplicación de consultas de favoritos, HTTP 404/503,
descarga manual/recuperación, bienvenida, descargas y generación de paquetes.
Falló el modo persistente esperando Fixture fresh (observó Home) y el segundo
ciclo de la instalación esperando Fixture retained (observó Home). El instalador
anterior no estaba disponible y no se hizo actualización desde 0.12 en ese run.
La cuota bloqueó además los dos uploads. No es un fallo solo de entrega y no se
declara corregida la reapertura ni demostrada pérdida de cookies. Fuente posterior
de sugerencias: CI pendiente. Antes de una Beta hay que reproducir y cerrar esta
regresión sin reintentar navegaciones arbitrarias ni ocultar el fallo.

## Checkpoint local · Liquid/CPU · Preview 2

Bloque posterior de diagnóstico: CefBeginTracing/CefEndTracing integrado con
activación explícita solo bajo almacenamiento de prueba y perfil temporal.
Compiló y pasó dos CTest; produjo JSON válido, 54.970 eventos y marcador complete
tras la captura de Home; cierre normal sin procesos propios de esa compilación.
La traza íntegra no se sube, solo el resumen revisado. No hay captura en uso normal,
ni puente web, ni políticas de CPU más agresivas. FEATHER-ENGINE.md detalla límites.
Este binario interno está en `<work>/cef-m014/build-local/build/package`; los
paquetes Preview 2 conservan exactamente el bloque anterior ya probado.

El panel Feather ahora muestra dos decimales de CPU y espera contadores estables
si aparecen/desaparecen procesos o faltan lecturas, en vez de sumar silenciosamente
solo los supervivientes. Siguen siendo posibles procesos de vida menor que el
intervalo. Comprobación visual real: CPU 0,47 % mostrada con precisión; no es una
medición de reposo competitivo. Con NORT_TEST_TRACE=1 pero perfil CEF persistente
la captura fue rechazada (sin carpeta de traza). Ambos cambios compilaron y los
dos CTest aprobaron. Pendiente prueba específica de churn de procesos en el panel.

CI nuevo: Rust 46325895580 y las 29 pruebas MSVC del job Windows aprobaron.
Windows 46325895581 se detuvo antes de compilar CEF porque el descubrimiento de
CMake devolvió dos ejecutables y trató ambas rutas como una. Se corrige tomando
solo el primer resultado; nueva validación remota pendiente. La compilación
local Preview 2 sí terminó. No se atribuye este fallo a CEF ni al código Rust.

Diagnóstico adicional: sonda de CPU/hilos propia con lectura Windows y duración
acotada, ejecutada durante 10,03 s en Home aislado: 0,1557 % del equipo, cohortes
estables. Una sola observación no valida el objetivo sostenido. El intento de
traza por flags de Chromium no generó archivo y se cerró normalmente, sin procesos
NORT residuales; ese intento motivó el bloque CEF descrito arriba. No se capturó ETW
global ni se modificaron procesos/configuración externos.

La actualización completa de 16 secciones está conservada en MISSION-014-LIQUID-CPU.md y tiene prioridad sobre las instrucciones visuales anteriores. No hay Beta validada. Este checkpoint sustituye los bloqueos históricos de compilación/entrega que se conservan más abajo.

- Recuperada la compilación Windows con las herramientas autorizadas; CEF binario oficial 156.0.32 / Chromium 156.0.8078.109, SHA256 fijado. No se recompiló Chromium. Preview 1 conservada y Preview 2 generada en `<Desktop>/NORT-Builds/0.20.0-preview.2`, con instalador, portable, README y hashes. Paquetes sin firma Authenticode.
- Omnibox Rust: palabras/frases y caracteres especiales se convierten en búsquedas; dominios, IP y localhost se distinguen de consultas. Rechaza protocolos peligrosos, controles, autoridades con credenciales y rutas locales implícitas. La validación final CEF sigue activa. FFI sin asignaciones transferidas ni escrituras parciales. Google predeterminado solo para configuraciones/perfiles nuevos; los existentes conservan su preferencia o el fallback anterior DuckDuckGo.
- Comprobación real Preview 2: Ctrl+L, búsqueda `chrome extensions` con resultados Google sin iniciar sesión, y `example.com` hacia HTTPS. Un perfil sintético nuevo guardó Search/default=1. No constituye validación de Google Accounts, MFA, Gmail, Docs ni Chrome Sync. Sugerencias locales de historial/favoritos y su navegación por teclado aún pendientes.
- Preview 2: cargo fmt --check, cargo check --locked Release MSVC, 24 pruebas del núcleo + 29 del puente y dos CTest aprobados. Compilación Release e instalador generados. CI del nuevo código pendiente; no atribuirle el verde del checkpoint anterior.
- Preview 1: dos reaperturas persistentes, HTTPS/AppContainer y cierre normal aprobados; instalación/actualización aislada con binarios 0.12 y Preview, conservación de datos, desinstalación y portable aprobados mediante instaladores de prueba sin accesos directos ni registro de navegador. No se instaló sobre el perfil del propietario. La prueba serial adicional se detuvo por falta de margen de RAM, sin cerrar programas ajenos.
- Medición Preview 1: tres sesiones sintéticas de 50 pestañas, una cargada y 49 pendientes, conservaron orden/activación. Mediana privada 166,92 MiB y primera respuesta sintética 492,22 ms; no equivale a 50 páginas cargadas ni demuestra ventaja sobre Chrome. BENCHMARKS-BETA.md conserva los límites y las muestras incompletas.
- Diagnóstico real Preview 2 chrome://gpu: GTX 1650 activa, ANGLE D3D11, Canvas/composición/raster/WebGL y Video Decode anunciados por hardware; proceso GPU sandboxed. No demuestra el decodificador empleado en un vídeo concreto ni explica todavía MotionMark/4K. WPR está disponible, WPA no se encontró; no se capturaron procesos personales ni se impuso límite artificial de CPU.

Siguiente bloque: perfilado acotado al navegador con carga equivalente, verificar cambios de procesos en el panel, completar Omnibox y comprobar preferencias heredadas/reapertura. Liquid, autenticación Google, extensiones, contraseñas y puertas Beta permanecen pendientes. Capturas locales auténticas en `<work>/cef-m014/evidence-preview2/`; no contienen cuentas del propietario.

## Misión 014 · Project Beta · Foundation en curso

Rama `mission-014/project-beta`, [PR privada #16](https://github.com/ahgrxx-ship-it/nova-browser/pull/16), base 6dbd555 de M013. Las 34 secciones completas están guardadas en BETA-MASTER-PLAN.md (671739b). No hay beta validada ni fusiones.

El último CI M013 pasó Rust, 28 pruebas MSVC, dos CTest, HTTPS/AppContainer, limpieza, reapertura persistente, 20 pendientes, descarga manual, bienvenida y descargas. La actualización desde 0.12 y desinstalación pasaron, pero la segunda apertura portable volvió a mostrar Home al solicitar la página sintética. Ese fallo bloqueó Foundation; no se atribuyó a pérdida de cookies ni se ocultó repitiendo hasta obtener verde. El checkpoint posterior se detalla abajo. 78942c9 añade clasificación de dirección y peticiones sintéticas booleanas, reutilizando el mismo binario cuando su código es idéntico.

BENCHMARKS-013.md conserva medianas, rangos y datos crudos de las mediciones anteriores. Con todas las páginas cargadas no se demuestra una mejora relevante frente a 0.12. La reducción al cerrar vistas se presenta por separado y con sus limitaciones. Las pruebas preparadas de Chrome 10/20 quedaron interrumpidas; no tienen resultados finales. No se repiten benchmarks para este checkpoint.

Checkpoint adicional: [CI dirigido 46291694269](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46291694269) reprodujo el fallo con el binario 6dbd555: la dirección seguía siendo la sintética, pero el servidor no recibió una segunda petición. No demuestra pérdida de cookies. Rust CI pasó. El siguiente cambio usa PostMessage para esa navegación igual que HTTPS; su validación remota sigue pendiente. GitHub rechazó subir otro artefacto por cuota de almacenamiento; no se borraron artefactos ni se activó facturación. El flujo evita volver a subir distribuciones idénticas durante pruebas por reutilización.

Se reprodujo en el candidato 6690d91 un bloqueo de restauración ante HTTP 404 con loopback y un perfil nuevo, y el navegador se cerró sin procesos propios residuales. La corrección 8127d71 pasó en Windows CI 46292628137: HTTP 404 y 503, cambio de pestaña, regreso y conservación de URL/orden/selección. También pasaron compilación, 28 pruebas MSVC, dos CTest, HTTPS/limpieza, 20 pendientes, descarga manual, bienvenida y transferencias. El envío PostMessage no corrigió la reapertura persistente/portable: sigue mostrando Home sin segunda petición sintética. El resultado global fue fallo; no se declara cerrada Foundation. Ambos uploads de paquetes fueron rechazados por cuota de artefactos.

GitHub Desktop volvió a funcionar y los commits hasta 2e47510 están subidos. 462acfd limita la restauración de fondo a una sola vista, prioriza exclusiones sobre un único vecino, veta precargas durante edición/navegación/cierre/GameSense y comprueba memoria actual con la política Rust existente. Las pestañas manualmente descargadas no se despiertan automáticamente; la selección bajo demanda permanece disponible. Se añaden casos de cola a CTest y cinco páginas HTTP retardadas para verificar concurrencia y metadatos. La prueba local se detuvo antes de crear perfiles por falta de margen; no se cerraron programas ajenos.

El mismo bloque endurece la preparación de Home: about:blank y abortos no equivalen a su finalización. 2e47510 añade etapas y flags numéricos en una propiedad de ventana solo para perfiles de prueba; no guarda URLs ni participa en decisiones de navegación/seguridad.

**Checkpoint validado: 2e47510.** [Rust CI 46293811571](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46293811571) pasó. [Windows 46293811553](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/46293811553) pasó compilación, 28 pruebas Rust MSVC, dos CTest, dos ciclos temporales, dos persistentes, restauración progresiva, cinco exclusiones con una petición HTTP en vuelo, 404/503, descarga manual y recuperación, bienvenida, preferencias, descargas/cancelación, generación del instalador, actualización 0.12 con conservación de datos, desinstalación y dos ciclos portable. La selección y los metadatos se conservaron. El bloqueo anterior de reapertura no se reprodujo con este bloque, pero la carrera exacta no se atribuye a una sola modificación: se aplicaron barrera Home y admisión de fondo juntas.

El resultado global del job es **fallo únicamente en Upload Windows test package** por cuota de artefactos. No se publicó ningún artefacto del run; no hay un nuevo ejecutable/instalador descargable ni una Beta validada. No se borraron versiones anteriores ni se activó facturación. La siguiente operación de entrega depende de recuperar capacidad de artefactos. Conservar 2e47510 como fuente probada; el checkpoint documental posterior conserva el mismo código y omite CI para evitar otra compilación idéntica.

Contraseñas, autocompletado personal, extensiones y Sync siguen sin habilitarse. Actualizaciones remotas y distribución Beta permanecen bloqueadas hasta cumplir sus puertas de seguridad y aceptación. Próximo bloque: recuperar la entrega del binario probado, comprobar sus parches de CEF y continuar Foundation/Feather 3.0 con las puertas de seguridad del plan maestro.

## Misión 013 · Feather 2.0 · en curso

Rama `mission-013/feather-v2`, [PR privada #15](https://github.com/ahgrxx-ship-it/nova-browser/pull/15)
hacia Misión 012, sin fusiones ni cambios en main. Histéresis Rust, veto de
interacción reciente, una optimización en vuelo, estados de pestaña, descarga
manual confirmada con recuperación de URL/título/orden, exclusiones y GameSense
manual persistente. EcoQoS solo en el hilo observador propio; no modifica juegos,
CEF media/red ni prioridades globales. No hay descarte automático de actividad
desconocida ni congelación que conserve todo el estado.

El bloque 6690d91 pasó Rust CI, 28 pruebas Rust MSVC, dos CTest y las comprobaciones
Windows de navegación, limpieza, persistencia, 20 pendientes, bienvenida y
transferencias. El instalador se generó, pero el test de actualización conservaba
el hash permitido de 0.9 y rechazó correctamente el 0.12 fijado. El siguiente
bloque admite exactamente el hash validado de 0.12 y veta ofertas nuevas de
descarga mientras se cierra una vista para optimización. Nueva validación en curso.
La revisión visual sustituyó el checkbox GameSense ilegible por un botón Slate
ON/OFF con cambios pendientes explícitos; se compila y añade regresión de UI.

Pruebas locales con el candidato 6690d91, perfiles nuevos: cinco vistas cargadas,
cuatro cierres confirmados, metadatos conservados y recuperación real por red.
Un formulario sintético con texto editado rechazó la descarga mediante
beforeunload; al seleccionarlo de nuevo conservaba el texto y no se recargó.
Después se cerró normalmente, sin procesos propios residuales. No son pruebas
con documentos, cuentas ni datos personales.

Mediciones repetidas de 5/10/20 y resultados exactos en BENCHMARKS-013.md (en curso).
Autenticación Google requiere revisión del propietario en perfil de prueba;
GOOGLE-ECOSYSTEM.md incluye procedimiento y límites oficiales. Sin contraseñas,
extracción de cookies, UA falso ni promesas de Chrome Sync. Media H.264/AAC no se
habilita copiando DLL ni distribuyendo códecs sin autorización.

## Misión 012 · Feather Ecosystem · en curso

Rama `mission-012/feather-ecosystem` desde 0.11, con [PR privada #14](https://github.com/ahgrxx-ship-it/nova-browser/pull/14), sin fusiones.
El bloque P0 copia la página de historial CEF para que sobreviva a la respuesta
Rust, acepta las dos variantes de keydown y envía el comando nativo de navegación
en la prueba de actualización antigua. Se añadió una regresión para rechazar una
oferta y conservar el historial visible sin reabrir el panel.

[Rust CI](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45858316683)
pasó. [Windows P0](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45858316720)
pasó compilación MSVC, 17 pruebas Rust, CTest, HTTPS/AppContainer, limpieza,
reapertura, bienvenida y la regresión de descargas. La preparación antigua con
comandos de UI seguía fallando; usar su apertura oficial de URL permitió pasar la
[actualización 0.9, desinstalación y portable](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45860768720)
sin recompilar el mismo binario ffe8927.

En Windows se probaron Ctrl+T desde CEF, Ctrl+Tab, Ctrl+Shift+Tab y Ctrl+W,
con cierre normal, cero procesos y sin perfil temporal residual. P0 quedó guardado antes de iniciar la restauración progresiva.
El bloque 8383468 pasó [Windows completo](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45862841730):
22 pruebas MSVC Rust, dos CTest, 20 pendientes/materialización/persistencia,
HTTPS/AppContainer, descargas, bienvenida y actualización real 0.9.
En el PC del propietario pasaron tres repeticiones de 5/10/20: una página
inicial y seis procesos, sin perder metadatos ni recargar la cargada al regresar.
La UI Feather guardó modo 1 y la exclusión docs.google.com en SQLite.
Paquetes firmados no disponibles; la compilación utilizable de este bloque está
en `NORT-Builds/0.12.0-preview-8383468`, con hashes comprobados.

Hay mediciones iniciales de 0.11 y Chrome con perfiles aislados de 1/5/10/20
pestañas: método, cifras y límites en [BENCHMARKS-012.md](BENCHMARKS-012.md).
La carga parcial de fondo en Chrome impide tratarlos como cargas idénticas.

[FEATHER-ENGINE.md](FEATHER-ENGINE.md) fija el contrato conservador: restauración
pendiente sin renderizadores y ninguna suspensión de trabajo desconocido.
[GOOGLE-ECOSYSTEM.md](GOOGLE-ECOSYSTEM.md) registra restricciones oficiales de CEF,
la validación manual todavía pendiente y un diseño futuro de Sync no implementado.

### Bloque de compatibilidad y biblioteca

El código 15cb039 añade lista de procesos propios en Feather (PID, compromiso,
working set y CPU), elimina las flechas blancas duplicadas en el desbordamiento,
conserva query/fragmentos funcionales y ofrece exportación HTML de favoritos a
un archivo nuevo. El filtro Rust omite enlaces con claves de autenticación
reconocidas; no es un detector universal de secretos. La exportación usa consultas
de 64 filas y el trabajador existente, sin sobrescribir archivos ni tocar perfiles.
Rust CI pasó 21 pruebas del núcleo y 24 del puente, incluidas las tres nuevas.
La [validación Windows completa](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45897818168)
pasó con el código 15cb039: 25 pruebas Rust MSVC, dos CTest, HTTPS, perfiles,
20 pestañas pendientes, bienvenida, descargas/cancelación y actualización real
0.9, desinstalación conservando datos y portable. [Rust CI](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45897818154)
también pasó. El ejecutable contiene SQLite compilado para MSVC; el fallo
0xc0000005 del antiguo arnés GNU independiente no se declara resuelto.

Se comprobó YouTube público a 1080p60 AV1 y 2160p60 VP9; en la muestra VP9 hubo
actividad VideoDecode del proceso GPU propio. Las APIs no anuncian H.264/AAC.
Drive redirige a su presentación pública y Maps renderiza sin autorizar ubicación.
No se comprobó inicio de sesión ni persistencia real de cuentas Google; no se
importan credenciales ni se eluden restricciones de CEF.

Entrega privada de pruebas: `NORT-Builds/0.12.0`, código 15cb039,
con instalador, portable, README y SHA256SUMS comprobados contra el artefacto
15154823257. Ejecutable en `0.12.0/Portable/NORT.exe`, versión 0.12.0.0,
sin firma Authenticode. Las versiones anteriores se conservaron.

La revisión local del mismo binario confirmó cinco pestañas (cuatro pendientes),
contadores por proceso, favorito e historial con URL completa, exportación desde
la UI con resultado «1 exportados, 0 omitidos», cierre sin procesos propios y
persistencia de selección/URL/favorito/preferencia Feather tras cerrar y reabrir
(estrella marcada). Ctrl+T abrió una sexta pestaña Home; se deja esa ventana abierta
con el perfil de prueba aislado. Capturas
reales en `docs/evidence/mission-012/`: Home, Feather, exportación e instalador.
El asistente local se canceló antes de instalar; `C:\NORT-Preview` no se creó.
La actualización real 0.9 se validó en CI con perfiles aislados, sin tocar el
perfil personal ni el acceso directo del propietario.

Refinamiento visual pendiente: el anillo de foco de la primera fila de procesos
es demasiado estrecho; aumentar su altura en un bloque posterior. La revisión
local actual cubre cinco pestañas; el desbordamiento de veinte conserva la prueba
funcional CI, pero su revisión visual manual final queda pendiente. No se atribuye
ningún ahorro a las páginas ya cargadas ni se considera completa la Misión 012.

Pendientes de la misión completa: suspensión de páginas cargadas (se protegen
siempre ante actividad desconocida), validación de cuentas y llamadas con el
propietario, migración autorizada de historial/preferencias, mejoras adicionales
de bienvenida/perfiles/biblioteca/idiomas, comparación multimedia equivalente
con Chrome, ensayos de 4/16 GB y presión controlada fuera del PC personal.
NORT Sync sigue siendo solo diseño, sin servidor ni facturación.

## Misión 011 · Core Experience · 0.11.0

La [PR privada #13](https://github.com/ahgrxx-ship-it/nova-browser/pull/13)
reutiliza los bloques útiles de la 010 y compara la entrega con la
referencia validada 0.9.0. Se implementaron barra Slate compacta de 40+44
píxeles lógicos, favicons HTTPS también desde CDN, carga por pestaña sin
animación continua, menú compacto y ajustes con apartados utilizables.
El selector de carpeta aplica las preferencias pendientes y el acceso a
aplicaciones predeterminadas utiliza Windows.

El gestor CEF conserva aprobación, tamaño, porcentaje, velocidad real,
cancelación confirmada, historial paginado SQLite, carpeta persistente y
mostrar en carpeta. Las operaciones de SQLite pasan por el trabajador Rust.
La publicación de archivos conserva la marca de Internet y evita reemplazos.

La [compilación 9b9a046](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45835979128)
pasó Windows MSVC, 17 pruebas del puente Rust, dos CTest, navegación HTTPS,
AppContainer de red, reapertura, bienvenida, descargas e instalación. La
actualización real desde el instalador 0.9.0 conservó favoritos, historial,
preferencias, cookies y un segundo perfil aislado.

En Windows 11 se abrieron Example Domain, Wikipedia, Google, Rust y GitHub
en cinco navegadores CEF independientes. Se comprobaron favicons, selección,
maximizar/restaurar, guardar un favorito, carpeta desde ajustes, descarga
exacta de 2 MiB con marca de Internet, mostrar en Explorador y cancelación.
Tras cerrar, quedaron cero procesos de esa distribución y SQLite conservó
el favorito, cinco visitas y los dos registros de descarga.

La revisión detectó un indicador HTTPS retenido durante una descarga HTTP.
El commit 8a4912f lo oculta cuando el texto de dirección difiere de la página
confirmada. El binario 8a4912f compiló y pasó las pruebas de componentes en
[Windows](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45842099110).
La comprobación local de la descarga HTTP confirmó que ya no muestra HTTPS.
Al reabrir esta distribución se conservaron cinco pestañas, el favorito,
Google como buscador, la carpeta y el historial de descargas.

Medición básica en el mismo equipo con dos arranques por versión. En 0.9
se observaron 1552/577 ms y 168,1/164,1 MiB privados. En el candidato 0.11
9b9a046 fueron 948/550 ms y 168,0/164,1 MiB, con seis procesos en ambos casos.
Se registró el título Home y la memoria 800 ms después. La muestra no
permite atribuir mejoras de rendimiento.

La distribución está en `NORT-Builds/0.11.0`: instalador, ZIP portable,
README y SHA256SUMS verificados. El ejecutable está en `Portable/NORT.exe`.
Carece de firma Authenticode. Se conservaron las distribuciones anteriores.
Las [capturas reales](docs/evidence/mission-011/README.md) documentan la entrega.

La última [validación de instalación](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45844854853)
reutilizó exactamente el binario 8a4912f para evitar recompilar. Falló al
navegar en el instalador antiguo 0.9 durante la preparación de datos,
antes de actualizar: esperaba Fixture fresh y observó Home. La actualización
pasó en 9b9a046, pero la validación del paquete final sigue pendiente.
[Rust CI](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45844855214) pasó.

Al cancelar una oferta de descarga sin aceptarla, el panel perdió
visualmente el historial hasta cerrarlo y abrirlo; los registros persistentes
continuaron intactos. Quedan por corregir este refresco y la ubicación
inicial de algunos diálogos en pantallas pequeñas. No se declara cerrada
la misión ni toda la CI aprobada.

La revisión de atajos con foco en contenido CEF queda
pendiente, aunque Ctrl+T funcionó desde el campo de dirección. El fallo
del montaje adicional SQLite GNU 0xc0000005 sigue sin causa confirmada.
La ruta Release MSVC utiliza SQLite integrado y pasó las pruebas indicadas.

## Misión 010 · implementación de experiencia

La [PR privada #12](https://github.com/ahgrxx-ship-it/nova-browser/pull/12) incorpora barra Slate con favicons y desbordamiento, Home local con accesos editables, bienvenida de cuatro pasos, paneles oscuros de ajustes y perfiles, biblioteca paginada con búsqueda y edición de favoritos, y descargas CEF con historial SQLite. Los avisos de navegación, sesiones e importación comparten la selección de español e inglés.

Las descargas conservan la marca de Internet, evitan reemplazar archivos y esperan confirmación de cancelación antes de cerrar. Se corrigieron la pérdida de finalizaciones al llenarse la cola y un terminador UTF-16 ausente en el renombrado Windows. La última corrección está en el commit 590e3e7.

Ese commit pasó compilación Windows, pruebas Rust MSVC, limpieza temporal, bienvenida y descargas en CI. La prueba del perfil persistente sigue fallando de forma intermitente esperando la página local, con Home como resultado. La ejecución anterior 10833b8 pasó la actualización desde 0.9.0. La descarga local del candidato anterior reveló el error de nombre que motivó 590e3e7. La descarga desde el ejecutable corregido sigue pendiente de comprobación local.

Por indicación del propietario se posponen las pruebas adicionales y las correcciones pendientes. La PR permanece en borrador. Quedan pendientes la revisión visual completa de la última compilación, DPI 125/150 %, restauración progresiva, exportación HTML y localización restante de mensajes técnicos. El error SQLite GNU 0xc0000005 sigue sin causa confirmada.

Los ejecutables ya extraídos en NORT-Builds son candidatos de prueba. El directorio 0.10.0-eaa6bb7 contiene una versión anterior al arreglo del nombre de descarga.

## Misión 009 · ecosistema y distribución

La [PR privada #11](https://github.com/ahgrxx-ship-it/nova-browser/pull/11) parte de la restauración de sesiones de la PR #10. El primer commit de 009 pasó Rust CI y los dos modos de arranque de la prueba Windows. El commit c5c79b5 pasó [Rust CI](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45383493876) con 21 pruebas del núcleo y 12 del puente. [Windows CI](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45383493563) pasó dos pruebas CTest y ocho ciclos con HTTPS y cierre sin procesos residuales, comprobando el token AppContainer del servicio de red. La reinstalación de la misma versión y su desinstalación conservaron la base SQLite de prueba. En Windows 11, cinco aperturas sucesivas confirmaron cookies y localStorage independientes en dos perfiles y su persistencia tras reiniciar. La prueba de importación de la rama guardó dos favoritos bajo Lectura y omitió un duplicado y un destino local. La comprobación adicional del puente GNU con la DLL SQLite de Python terminó con 0xc0000005. La distribución utiliza SQLite integrado y pasó los ciclos de Windows. La matriz de compatibilidad distingue los resultados del cliente oficial Chrome-style de los de NORT Alloy. El gestor de descargas permanece pendiente.


La [PR #3](https://github.com/ahgrxx-ship-it/nova-browser/pull/3) pasó CI y se
integró en `main` mediante `2e5df2d`. Sus commits ya contenían la PR #1.
Se conservan la base Rust 0.2.0, el informe de OpenCode y el nombre del
repositorio privado `nova-browser`.

La [PR #4](https://github.com/ahgrxx-ship-it/nova-browser/pull/4) contiene
un prototipo aislado en `spikes/cef-shell/`. El cliente NORT construido en
GitHub Actions abrió Example Domain en Windows 11 x64. También pasó la
navegación desde la barra y las pruebas de Atrás, Adelante y Recargar.
Pasaron formato, compilación y las 21 pruebas unitarias Rust.

El sandbox de renderizadores y la separación efectiva del iframe entre
sitios quedaron comprobados. El diagnóstico mostró el servicio de red
como `Not Sandboxed` y el cierre dejó el directorio del perfil temporal
aunque todos los procesos terminaron. Ver [ENGINE-SPIKE.md](ENGINE-SPIKE.md)
para la evidencia y las instrucciones de reproducción.

Antes de ampliar la compatibilidad, investigar la limpieza del perfil
temporal y evaluar la política del sandbox del servicio de red. Después,
continuar con las mediciones y las puertas de seguridad de ADR-0001.

## Auditoría ligera 003.5

El cierre llega a `CefShutdown()` antes de intentar borrar el perfil. El
código llama a `remove_all` una sola vez y descarta su error, también si
falla la inicialización. El perfil residual todavía contenía `cef.log`
y datos de CEF. La hipótesis principal es un archivo abierto al intentar
borrar, por ejemplo el log alojado dentro del perfil. También es posible
un problema de permisos. El fallo exacto queda por medir.

Pasos mínimos para la Misión 004:

1. Registrar el resultado de la limpieza y el código de error de Windows,
   sin URLs ni rutas de usuario. Si el error apunta al log, separarlo del
   perfil o cerrar su escritor antes del borrado. Reintentar de forma
   acotada solo ante bloqueos transitorios. Si un recurso vive hasta la
   salida del proceso, diferir ese caso hasta que el proceso haya terminado.
2. Usar una raíz temporal exclusiva por usuario, con permisos restringidos,
   y borrar solo el directorio único creado por esa ejecución. Validar la
   identidad del directorio y su pertenencia a la raíz registrada. El
   borrado debe rechazar puntos de reanálisis sin seguirlos y abortar si
   cambia la identidad comprobada. Evitar barridos por prefijo o borrar un
   directorio preexistente ante un fallo de creación.
3. Aceptar el cambio cuando el cierre normal elimine solo el perfil propio,
   un archivo bloqueado produzca un diagnóstico y un fallo controlado si
   persiste, y dos sesiones simultáneas, un directorio vecino y un destino
   externo de una junction queden intactos.
4. El servicio de red figura como `Not Sandboxed` en NORT y en el cliente
   oficial de la misma distribución. Esto apunta al comportamiento de la
   distribución y del entorno, sin establecer su causa. El sandbox de
   renderizadores y Site Isolation tienen evidencia independiente. Si se
   ensaya una configuración compatible, verificar el estado del servicio
   en `chrome://sandbox/` y que HTTPS funciona. Si sigue sin aislamiento,
   registrar el resultado exacto y mantener el uso limitado a pruebas.

## Misión 004

El host usa un perfil creado de forma exclusiva y lo limpia mediante
identificadores y handles de Windows. Los errores persistentes conservan
el directorio y generan un diagnóstico por sesión. Windows CI comprueba
la seguridad del borrado y dos ciclos de HTTPS, cierre y reapertura.

El cliente solicita el sandbox de red de Chromium desde CEF. Consultar
[ENGINE-SPIKE.md](ENGINE-SPIKE.md) para la distinción entre configuración
y evidencia en ejecución. Localmente pasaron formato, compilación y las
21 pruebas Rust.

### Resultado verificado

La [PR #5](https://github.com/ahgrxx-ship-it/nova-browser/pull/5) queda
abierta contra la rama del prototipo. La CI de Windows detectó primero
el error 32 de uso compartido. El limpiador diferido espera la salida
del proceso exacto y vuelve a verificar la identidad del perfil. Pasaron
las pruebas de archivos y dos ciclos de HTTPS, cierre y reapertura, sin
procesos ni perfiles residuales. Pasó también la CI de Rust.

En Windows 11 x64, el artefacto aprobado mostró el servicio de red como
`Network` y Windows confirmó un token AppContainer. Se mantuvieron el
sandbox de renderizadores y Site Isolation. Pasaron HTTPS, Atrás,
Adelante, Recargar y el cierre local. La comparación con el cliente
oficial sigue abierta. La próxima tarea es reproducir el aislamiento
en otro equipo Windows limpio y registrar si Chromium hace fallback.

## Misión 005 — Tab Core

Cada pestaña tiene su propio navegador CEF, historial y estado de página.
La barra Win32 incluye el botón +, títulos, selección y atajos. Las vistas
inactivas permanecen vivas. Se conserva el perfil temporal de sesión y el
cierre de CEF espera a que terminen todas las pestañas.

Las pruebas del gestor cubren identificadores, selección, historial de
controles y cierre. La prueba Windows abre tres pestañas, cierra una, vuelve
a abrir una tercera y comprueba que el cierre de la ventana libera el perfil
y termina los procesos. Los resultados se verifican en GitHub Actions.

## Misión 006 — Future UI

El prototipo usa una barra Win32 oscura con pestañas compactas, botón de
cierre por pestaña, iconos de navegación y un indicador de carga por pestaña.
Conserva los controles nativos de ventana y adapta las barras al DPI de
Windows. Inicio y Ctrl+T abren NORT Home, un recurso HTML y CSS incluido
en el binario. La búsqueda envía un formulario HTTPS a DuckDuckGo.
La prueba Windows comprueba la página local, navegación HTTPS, apertura de
varias pestañas, cierre y limpieza del perfil. Los resultados se registran
en la PR de la misión.

## Misión 006.5 — NORT Slate

La interfaz Win32 y NORT Home usan la paleta Slate. Las pestañas y la barra
de direcciones tienen esquinas redondeadas y el indicador de carga cambia
a gris azulado. La brújula se incluye en NORT Home y en los recursos del
ejecutable en cinco tamaños. La prueba Windows comprueba ambos iconos de
clase, el inicio local, la navegación HTTPS y la limpieza del perfil.

## Misión 007 — Persistent Browser Core

La barra Slate añade una estrella para guardar o quitar la página actual y
un menú nativo de favoritos e historial. Ambos permiten abrir y eliminar
entradas. El historial también ofrece borrado completo con confirmación.

Rust guarda ambos conjuntos en SQLite bajo `%LOCALAPPDATA%\NORT Browser`,
separado del perfil temporal de Chromium. Un hilo procesa las operaciones
de disco y devuelve resultados a Win32. La CI comprueba que un favorito
sobrevive al cierre, a la limpieza del perfil y al siguiente inicio.
La [guía del prototipo](spikes/cef-shell/README.md) describe qué se guarda.

El commit `bb0f715` pasó la CI de Rust con 21 pruebas del núcleo y cinco
del almacenamiento, además de la compilación Windows, dos pruebas CTest
y dos ciclos de favoritos persistentes y limpieza. En Windows 11 se
comprobó guardar Example Domain, consultarlo en Favoritos y verlo en
Historial. Después de cerrar, SQLite conservó un favorito y una visita
y el perfil temporal había desaparecido.

## Misión 008 — En desarrollo

La rama `mission-008/sessions-downloads` añade la migración a esquema 2
y una instantánea transaccional de hasta 64 pestañas con orden y selección.
El menú permite elegir restauración al inicio o NORT Home y recuperar la
sesión anterior. Las URL se validan y conservan la política de descarte de
consulta y fragmento. La restauración actual abre las vistas de CEF de
todas las pestañas. Las pruebas de arranque comprueban su recuperación.

El commit `582c603` pasó la compilación Windows, dos pruebas CTest y dos ciclos de reapertura con restauración de tres pestañas, favoritos persistentes y limpieza del perfil. La CI de Rust aprobó las 21 pruebas del núcleo y ocho de almacenamiento y sesiones. El mensaje recibido de
la misión se interrumpe antes de los requisitos del gestor de descargas.
Esa parte queda pendiente de completar el alcance.

## M016 Connected checkpoint · 1 December 2026

Connected launcher selects Chrome Runtime inside NORT with a separate application/profile root and WebConnected cache. The existing Alloy entry remains available. User-gesture web popups are owned tabs with CEF opener semantics. The official extension manager is exposed only in Chrome Runtime. Chrome Bookmarks JSON now uses the existing reviewed transactional importer alongside HTML.

Windows Release compiled using the previously installed workspace Rust MSVC toolchain. 34 bridge Rust tests and 3 CTest tests passed. DPAPI synthetic encryption boundary tests passed; the boundary is deliberately not a password manager or autofill feature. Real credentials remain disabled.

Runtime extension, popup, Google authentication, cross-profile UI and restart acceptance tests remain unverified: automatic approval review rejected launching the isolated runtime test with a generic blocked-by-policy result. No CPU improvement, extension compatibility or Google login success is claimed. Full CI restart regression remains open.

Local candidate packages are under <Desktop>/NORT-Builds/0.20.0-connected-m016. Independent desktop shortcut uses the embedded official compass and a separate Connected profile. Installer has independent AppId, directory and shortcuts and does not register URL associations. Packages are unsigned; installation/update acceptance is pending. Google official account page can be prepared with NORT-Connected.exe --google. Sync, real extension installation, credential storage/import/autofill and wider migration categories remain pending.
