# Google y experiencia personal · Misión 012

## Límites oficiales

Google distingue los servicios web, los flujos OAuth de aplicaciones y la
sincronización del navegador. Su ayuda identifica CEF entre los entornos que
pueden bloquearse para iniciar sesión. La política OAuth prohíbe dirigir la
autorización a un agente incrustado controlado por el desarrollador.

Fuentes oficiales consultadas el 26-11-2026:
- [Navegadores admitidos y CEF](https://support.google.com/accounts/answer/7675428?hl=en).
- [Política OAuth](https://developers.google.com/identity/protocols/oauth2/policies).
- [Restricciones de las APIs de Chromium y Sync](https://www.chromium.org/developers/how-tos/api-keys/).

NORT no cambia su identidad para eludir esos controles, no importa cookies ni
credenciales de Chrome y no incorpora formularios propios de contraseña Google.
Una página pública que carga no demuestra autenticación, edición ni persistencia
de una cuenta. Si Google bloquea CEF, el bloqueo se respeta. Abrir OAuth de una
aplicación en el navegador del sistema no transfiere una sesión web a NORT.

## Matriz de validación

| Servicio | Página pública | Cuenta y operación real | Persistencia entre perfiles/actualización |
|---|---|---|---|
| Accounts | Pendiente en 0.12 | Manual; posible restricción CEF | Pendiente |
| Gmail | Pendiente | Pendiente manual | Pendiente |
| YouTube | Reproducción pública 1080p60 AV1 y 2160p60 VP9 | Cuenta pendiente manual | Pendiente |
| Drive | Redirige a presentación pública de Workspace; renderiza | Pendiente manual | Pendiente |
| Docs | Pendiente | Edición/guardado pendientes | Pendiente |
| Sheets | Pendiente | Edición/guardado pendientes | Pendiente |
| Calendar | Pendiente | Pendiente manual | Pendiente |
| Maps | Mapa renderiza tras rechazar cookies opcionales | Pendiente manual | Pendiente |
| Meet | Pendiente | Cámara/micrófono y llamada pendientes | Pendiente |

Prueba pública con 0.12 (8383468), perfil vacío sin cuenta. No se autorizaron
cámara, micrófono ni ubicación. No se publican coordenadas ni identificadores de
consentimiento. Vídeo, códecs y límites: `BENCHMARKS-012.md`.

La persistencia local usa los perfiles Chromium separados ya existentes, sujeta
a expiración y decisiones de Google. La prueba sintética de cookies entre
sesiones no se presenta como prueba de las cuentas de estos nueve servicios.
La distribución tampoco anuncia H.264/AAC en las APIs multimedia: no se
promete compatibilidad completa de videollamadas. VP9 y AV1 sí se anuncian;
la reproducción pública y los detalles están en `BENCHMARKS-012.md`.
El cliente actual bloquea popups; cualquier apertura compatible necesita conservar
la política de navegación, el perfil y el control de gestos del usuario. No se
rebaja esa protección para declarar compatibilidad sin evidencia.

## Migración

La entrada admitida es un HTML exportado explícitamente de favoritos: vista
previa, selección y confirmación, con originales intactos. Consultar `migration.rs`.
Se añadió exportación HTML de favoritos desde Biblioteca: archivo nuevo elegido
por el usuario, sin reemplazar archivos, páginas de 64 filas y escritura en el
trabajador Rust. Se rechazan rutas internas, enlaces/reparse points y destinos
protegidos; un fallo puede dejar un archivo parcial nuevo, nunca borrar otro.
La importación conserva su límite de 4 MiB y 2000 elementos, por lo que exportaciones
mayores requieren selección externa antes de reimportarlas en esta versión.

Las URLs conservan parámetros y fragmentos funcionales. Se omiten enlaces con
credenciales reconocibles en claves de query/fragmento, en vez de truncarlos.
Este filtro conservador no es detección general de secretos: los datos de
navegación siguen siendo privados y locales. No hay retroactividad sobre URLs
que ya se guardaron truncadas.

No se leen almacenes protegidos de Chrome. Historial y preferencias requieren
formato de exportación documentado y revisión previa. Contraseñas se mantienen
fuera de alcance hasta disponer de almacenamiento protegido y auditoría; no se
acepta CSV de contraseñas en texto plano en esta versión.

## Diseño futuro de NORT Sync — no implementado

Separar identificadores del registro de sus URLs; cambios con versión, id de
dispositivo y tombstones para eliminaciones. Favoritos y preferencias por defecto;
historial solo mediante consentimiento y retención explícita. Pestañas como
instantáneas de URLs, nunca cookies, formularios o credenciales.

El servidor sería un transporte de datos cifrados. Claves por cuenta y por
dispositivo, verificación de nuevos dispositivos, revocación y rotación; custodia
local mediante protección de Windows y recuperación que no permita al servidor
leer contenido. Usar criptografía estándar auditada, con autenticación de los
metadatos y protección contra repetición; no diseñar un cifrado propio.

Resolución por tipo: operaciones de carpetas/favoritos con identidad estable y
conflictos visibles; preferencias por versión; visitas con ids únicos; borrados
con tombstones y horizonte de retención. Nunca volver a introducir datos borrados
sin decisión del usuario. No hay servidores desplegados, facturación ni sincronía
activa. Chrome Sync continúa restringido y no es una función de NORT.


## Misión 013 · comprobación manual de cuentas preparada

No hay cuenta de prueba autorizada disponible al agente. No se solicitan
contraseñas ni se automatizan formularios de autenticación. La matriz pública
0.12 no se convierte en prueba de sesión 0.13. Accounts, Gmail, Drive, Docs,
Sheets, Calendar y Meet autenticados siguen pendientes del propietario.

Procedimiento del propietario en un perfil NORT de prueba separado:
1. Abrir los servicios mediante sus dominios oficiales e iniciar sesión en la
   página Google, sin copiar contraseñas/tokens a NORT ni al informe.
2. Anotar solo éxito o mensaje de rechazo de navegador, sin capturar correo,
   documentos, identificadores, QR, cookies ni la URL OAuth completa.
3. Probar Gmail, un documento/hoja descartable, Calendar y Maps; luego una llamada
   de prueba solo con permiso explícito de cámara/micrófono si el adaptador lo
   ofrece. No abrir documentos reales durante capturas.
4. Cerrar normalmente, reabrir el mismo perfil, y comprobar la sesión. Usar un
   segundo perfil para confirmar que no hereda la cuenta. Actualizar usando
   perfiles de prueba; un reinicio de Windows queda a cargo del propietario.
5. Si aparece una restricción CEF, conservar el texto de error sin datos de cuenta.
   Respetarla: no falsificar UA, no desactivar TLS/sandbox ni extraer cookies.

El cliente bloquea popups y no dispone todavía de un panel de permisos multimedia
completo. Son límites de NORT que requieren integración oficial de los handlers
CEF, gestos de usuario y decisiones por origen; no se elimina el bloqueo de forma
global para declarar compatibilidad. Tampoco se intenta eludir las políticas de
OAuth con un navegador incrustado o transferir sesiones del navegador del sistema.

Media Engine conserva el mismo CEF. [Google documenta](https://support.google.com/webdesigner/answer/10043691)
los argumentos de compilación de códecs propietarios y la necesidad de acuerdos
con sus titulares. [Chromium Audio/Video](https://www.chromium.org/audio-video/)
distingue el branding y los códecs adicionales de Chrome. Tener H.264 en la GPU
no hace que el CEF actual pueda reproducirlo. No se copian DLL de Chrome ni se
redistribuyen componentes propietarios; una futura distribución compatible
requiere proveedor autorizado y revisión de licencias. No se recompila Chromium.
