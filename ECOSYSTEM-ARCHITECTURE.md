# NORT Ecosystem · Windows x64

## Punto de partida

La PR #10 aporta favoritos, historial y recuperación del orden y pestaña activa. El adaptador CEF sigue rechazando descargas. La rama 009 conserva CEF 156.0.30+g6028375 y Chromium 156.0.8078.96. Cada pestaña es una vista Alloy independiente dentro del proceso de navegador, con el contexto global del perfil activo.

## Perfiles y migración

El perfil Personal reutiliza la base SQLite existente en LocalAppData/NORT Browser. Los perfiles nuevos reciben un UUID generado por Windows y una base por perfil en Profiles/<UUID>. La etiqueta visible se guarda por separado del identificador. La elección se aplica al iniciar el navegador. Archivar oculta el perfil y conserva sus archivos.

El directorio Web de cada perfil sirve como root_cache_path y cache_path para el contexto global CEF. Chromium conserva localStorage y cookies persistentes según su caducidad. El cierre de sesión, la revocación en el servidor y las cookies de sesión siguen sus propias reglas. El modo temporal de pruebas crea exclusivamente un TemporaryProfile propio. La edición portable mantiene sus datos en LocalAppData/NORT Portable en el equipo anfitrión.

La migración 2→3 añade al favorito su ruta de carpetas como una lista JSON de nombres. El importador lee un HTML UTF-8 exportado por Chrome que el usuario selecciona. Los límites son 4 MiB, 2.000 enlaces y 32 niveles. La vista previa y el procesamiento del fichero se realizan en el worker Rust. El diálogo presenta la ruta, título y destino de cada favorito. Confirmar envía índices vinculados a esa lectura. Cancelar descarta la selección. Una transacción parametrizada inserta las URL compatibles y conserva los favoritos existentes en caso de duplicado. Se aplica la política heredada que excluye consultas, fragmentos, credenciales y destinos internos. Las carpetas vacías no se importan.

Chrome documenta la exportación de favoritos. Para historial, ajustes y pestañas hace falta especificar un formato de intercambio y revisar cada categoría antes de habilitarla. No se inspeccionan los ficheros de otros navegadores. [Ayuda de Chrome](https://support.google.com/chrome/answer/96816?hl=en)

## Identidad y compatibilidad

El inicio de sesión en Gmail ocurre en el sitio. Un futuro inicio de sesión de la aplicación mediante Google requeriría un cliente OAuth registrado, navegador del sistema, PKCE y retorno validado. Ninguno de estos flujos concede acceso al almacén privado de Chrome Sync. [Política OAuth](https://developers.google.com/identity/protocols/oauth2/policies) · [Restricciones de Chromium](https://blog.chromium.org/2021/01/limiting-private-api-availability-in.html?hl=en)

## Opciones de motor

| Opción | Compatibilidad y coste técnico |
| --- | --- |
| CEF fijado | Binarios oficiales, actualización del adaptador y pruebas de regresión por versión. El contexto de Chromium cubre el almacenamiento web. Las API de extensiones que dependen de la interfaz Chrome requieren otro estilo de ventana. |
| Chromium Content API | Mayor control del embedder. Obliga a mantener la compilación y más integración de permisos, procesos, interfaz y plataforma. El cambio por sí solo no proporciona Chrome Sync ni extensiones completas. |
| Fork de Chromium | Permite reutilizar más componentes de interfaz y extensiones. Exige integrar parches de seguridad, construir, probar y distribuir cada actualización. Los servicios privados y licencias multimedia siguen siendo externos. |

Conservar CEF. Medir tiempo de arranque, memoria y compatibilidad de una ventana Chrome-style frente a Alloy antes de considerar un fork. No hay medidas comparativas que justifiquen una migración. [Arquitectura CEF](https://github.com/chromiumembedded/cef/blob/master/docs/architecture.md) · [Límites de Alloy](https://github.com/chromiumembedded/cef/issues/3859)

## Contraseñas y sincronización futuras

Un gestor de contraseñas necesitaría un almacén por perfil con claves protegidas mediante DPAPI en ámbito de usuario, confirmación local para revelar o exportar, asociación estricta a origen HTTPS y gesto de usuario para autocompletar. Definir pruebas con orígenes parecidos, iframes de terceros, cambio de cuenta, copia de seguridad y recuperación. Una revisión de seguridad debe preceder a la importación voluntaria de secretos y al primer uso con datos reales. La revisión debe contemplar que cualquier proceso que ya actúe bajo la misma cuenta de Windows puede solicitar el descifrado. [DPAPI de Windows](https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata)

NORT Sync podría almacenar en un servicio objetos cifrados por dispositivo con identificadores aleatorios, versiones y marcas de borrado. Las claves de datos se envolverían para los dispositivos autorizados. Hay que diseñar alta de un dispositivo, rotación al revocar y recuperación con una clave que conserve el usuario. El historial sería optativo. Resolver conflictos de favoritos por campo y conservar ambas versiones en caso ambiguo. El servidor solo recibiría datos cifrados y el mínimo de metadatos de entrega. Estimación de capacidad, bajo el supuesto de 1 MiB cifrado por cuenta y diez transferencias completas mensuales: 1.000 cuentas suponen aproximadamente 1 GiB almacenado y 10 GiB transferidos al mes, además de operaciones y copias. El coste de un servicio depende de proveedor, región y volumen. El coste de infraestructura desplegada en esta misión es cero.

## Distribución

Inno Setup admite instalación por usuario y desinstalación con inventario de archivos. El ejecutable bootstrap de CEF y NORT.dll permanecen juntos. La carpeta de programa contiene las licencias CEF y Chromium. Los datos viven fuera de ella. Los paquetes de prueba se intercambian mediante Actions privado y hashes SHA-256. Para distribución pública se necesitará firma Authenticode y sellado de tiempo, protección de clave y verificación de firma antes de actualizar. [Firma y verificación con SignTool](https://learn.microsoft.com/en-us/windows/win32/seccrypto/signtool) · [Instalación por usuario](https://jrsoftware.org/ishelp/topic_setup_privilegesrequired.htm)
