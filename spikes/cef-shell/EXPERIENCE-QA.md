# Revisión de experiencia · 0.10.0

## Observación inicial

La versión 0.9 se abrió en Windows 11 con datos ficticios. La barra usaba los controles compactos del prototipo, la pestaña carecía de favicon y los paneles de configuración e importación mezclaban colores nativos claros con Slate. Los favoritos y el historial se consultaban mediante menús. El gestor de descargas estaba pendiente.

Se conservó una captura local del Home anterior para comparar el mismo navegador después de compilar.

## Validación en curso

El primer commit de 0.10 compiló con MSVC, pasó 14 pruebas del puente SQLite integrado y las dos pruebas CTest de pestañas y limpieza segura. Pasó dos ciclos de navegación HTTPS con verificación del token AppContainer de red y cierre. El modo de perfil persistente falló esperando la página del servidor local. El siguiente commit protege el texto que se está editando en la barra frente a actualizaciones de navegación y añade pruebas de bienvenida, preferencias y descargas.

La revisión visual de la distribución 0.10 y la actualización desde 0.9 siguen pendientes. Este documento registra pruebas ejecutadas y no constituye una aprobación de distribución.

## SQLite

La prueba GNU de la misión anterior salió con 0xc0000005 usando una DLL SQLite externa de Python. La configuración de distribución compila SQLite dentro de la biblioteca Rust. La prueba MSVC del primer commit 0.10 pasó las 14 pruebas del puente. El fallo GNU sigue sin una causa confirmada. Para reproducirlo es necesario conservar el ejecutable de prueba, la DLL, sus versiones y el contexto de carga, y obtener una traza de la excepción. Una pasada MSVC no demuestra la causa del fallo GNU.

## Pendientes de alcance

- Validar 100 %, 125 % y 150 % de DPI y los estados de foco mediante capturas reales.
- Revisar todas las pantallas y los estados vacíos después de descargar la compilación.
- La restauración actual conserva URL y orden y crea las pestañas al iniciar. La carga progresiva queda pendiente.
- Los ajustes interactivos incorporados son idioma, buscador y arranque. Las categorías informativas muestran lo que está disponible.
- El instalador conserva el asistente moderno de Inno Setup. La revisión visual y la prueba de actualización requieren el artefacto privado.
