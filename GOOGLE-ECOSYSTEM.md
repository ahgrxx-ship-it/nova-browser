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
| YouTube | Pendiente | Pendiente manual | Pendiente |
| Drive | Pendiente | Pendiente manual | Pendiente |
| Docs | Pendiente | Edición/guardado pendientes | Pendiente |
| Sheets | Pendiente | Edición/guardado pendientes | Pendiente |
| Calendar | Pendiente | Pendiente manual | Pendiente |
| Maps | Pendiente | Pendiente manual | Pendiente |
| Meet | Pendiente | Cámara/micrófono y llamada pendientes | Pendiente |

La persistencia local usa los perfiles Chromium separados ya existentes, sujeta
a expiración y decisiones de Google. La prueba sintética de cookies entre
sesiones no se presenta como prueba de las cuentas de estos nueve servicios.
El cliente actual bloquea popups; cualquier apertura compatible necesita conservar
la política de navegación, el perfil y el control de gestos del usuario. No se
rebaja esa protección para declarar compatibilidad sin evidencia.

## Migración

La entrada admitida es un HTML exportado explícitamente de favoritos: vista
previa, selección y confirmación, con originales intactos. Consultar `migration.rs`.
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
