# Estado de desarrollo de NORT Browser

Actualizado el 26 de noviembre de 2026.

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
