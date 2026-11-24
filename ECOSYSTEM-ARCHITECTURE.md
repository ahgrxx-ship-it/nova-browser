# NORT Ecosystem Â· Windows x64

## Punto de partida

La PR #10 aporta favoritos, historial y recuperaciÃ³n del orden y pestaÃ±a activa. El adaptador CEF sigue rechazando descargas. La rama 009 conserva CEF 156.0.30+g6028375 y Chromium 156.0.8078.96. Cada pestaÃ±a es una vista Alloy independiente dentro del proceso de navegador, con el contexto global del perfil activo.

## Perfiles y migraciÃ³n

El perfil Personal reutiliza la base SQLite existente en LocalAppData/NORT Browser. Los perfiles nuevos reciben un UUID generado por Windows y una base por perfil en Profiles/<UUID>. La etiqueta visible se guarda por separado del identificador. La elecciÃ³n se aplica al iniciar el navegador. Archivar oculta el perfil y conserva sus archivos.

El directorio Web de cada perfil sirve como root_cache_path y cache_path para el contexto global CEF. Chromium conserva localStorage y cookies persistentes segÃºn su caducidad. El cierre de sesiÃ³n, la revocaciÃ³n en el servidor y las cookies de sesiÃ³n siguen sus propias reglas. El modo temporal de pruebas crea exclusivamente un TemporaryProfile propio. La ediciÃ³n portable mantiene sus datos en LocalAppData/NORT Portable en el equipo anfitriÃ³n.

La migraciÃ³n 2â†’3 aÃ±ade al favorito su ruta de carpetas como una lista JSON de nombres. El importador lee un HTML UTF-8 exportado por Chrome que el usuario selecciona. Los lÃ­mites son 4 MiB, 2.000 enlaces y 32 niveles. La vista previa y el procesamiento del fichero se realizan en el worker Rust. El diÃ¡logo presenta la ruta, tÃ­tulo y destino de cada favorito. Confirmar envÃ­a Ã­ndices vinculados a esa lectura. Cancelar descarta la selecciÃ³n. Una transacciÃ³n parametrizada inserta las URL compatibles y conserva los favoritos existentes en caso de duplicado. Se aplica la polÃ­tica heredada que excluye consultas, fragmentos, credenciales y destinos internos. Las carpetas vacÃ­as no se importan.

Chrome documenta la exportaciÃ³n de favoritos. Para historial, ajustes y pestaÃ±as hace falta especificar un formato de intercambio y revisar cada categorÃ­a antes de habilitarla. No se inspeccionan los ficheros de otros navegadores. [Ayuda de Chrome](https://support.google.com/chrome/answer/96816?hl=en)

## Identidad y compatibilidad

El inicio de sesiÃ³n en Gmail ocurre en el sitio. Un futuro inicio de sesiÃ³n de la aplicaciÃ³n mediante Google requerirÃ­a un cliente OAuth registrado, navegador del sistema, PKCE y retorno validado. Ninguno de estos flujos concede acceso al almacÃ©n privado de Chrome Sync. [PolÃ­tica OAuth](https://developers.google.com/identity/protocols/oauth2/policies) Â· [Restricciones de Chromium](https://blog.chromium.org/2021/01/limiting-private-api-availability-in.html?hl=en)

## Opciones de motor

| OpciÃ³n | Compatibilidad y coste tÃ©cnico |
| --- | --- |
| CEF fijado | Binarios oficiales, actualizaciÃ³n del adaptador y pruebas de regresiÃ³n por versiÃ³n. El contexto de Chromium cubre el almacenamiento web. Las API de extensiones que dependen de la interfaz Chrome requieren otro estilo de ventana. |
| Chromium Content API | Mayor control del embedder. Obliga a mantener la compilaciÃ³n y mÃ¡s integraciÃ³n de permisos, procesos, interfaz y plataforma. El cambio por sÃ­ solo no proporciona Chrome Sync ni extensiones completas. |
| Fork de Chromium | Permite reutilizar mÃ¡s componentes de interfaz y extensiones. Exige integrar parches de seguridad, construir, probar y distribuir cada actualizaciÃ³n. Los servicios privados y licencias multimedia siguen siendo externos. |

Conservar CEF. Medir tiempo de arranque, memoria y compatibilidad de una ventana Chrome-style frente a Alloy antes de considerar un fork. No hay medidas comparativas que justifiquen una migraciÃ³n. [Arquitectura CEF](https://github.com/chromiumembedded/cef/blob/master/docs/architecture.md) Â· [LÃ­mites de Alloy](https://github.com/chromiumembedded/cef/issues/3859)

## ContraseÃ±as y sincronizaciÃ³n futuras

Un gestor de contraseÃ±as necesitarÃ­a un almacÃ©n por perfil con claves protegidas por Windows, confirmaciÃ³n local para revelar o exportar, asociaciÃ³n estricta a origen HTTPS y gesto de usuario para autocompletar. Definir pruebas con orÃ­genes parecidos, iframes de terceros, cambio de cuenta, copia de seguridad y recuperaciÃ³n. Una revisiÃ³n de seguridad debe preceder a la importaciÃ³n voluntaria de secretos y al primer uso con datos reales.

NORT Sync podrÃ­a almacenar en un servicio objetos cifrados por dispositivo con identificadores aleatorios, versiones y marcas de borrado. Las claves de datos se envolverÃ­an para los dispositivos autorizados. Hay que diseÃ±ar alta de un dispositivo, rotaciÃ³n al revocar y recuperaciÃ³n con una clave que conserve el usuario. El historial serÃ­a optativo. Resolver conflictos de favoritos por campo y conservar ambas versiones en caso ambiguo. El servidor solo recibirÃ­a datos cifrados y el mÃ­nimo de metadatos de entrega. EstimaciÃ³n de capacidad, bajo el supuesto de 1 MiB cifrado por cuenta y diez transferencias completas mensuales: 1.000 cuentas suponen aproximadamente 1 GiB almacenado y 10 GiB transferidos al mes, ademÃ¡s de operaciones y copias. El coste de un servicio depende de proveedor, regiÃ³n y volumen. El coste de infraestructura desplegada en esta misiÃ³n es cero.

## DistribuciÃ³n

Inno Setup admite instalaciÃ³n por usuario y desinstalaciÃ³n con inventario de archivos. El ejecutable bootstrap de CEF y NORT.dll permanecen juntos. La carpeta de programa contiene las licencias CEF y Chromium. Los datos viven fuera de ella. Los paquetes de prueba se intercambian mediante Actions privado y hashes SHA-256. Para distribuciÃ³n pÃºblica se necesitarÃ¡ firma Authenticode y sellado de tiempo, protecciÃ³n de clave y verificaciÃ³n de firma antes de actualizar. [InstalaciÃ³n por usuario](https://jrsoftware.org/ishelp/topic_setup_privilegesrequired.htm)
