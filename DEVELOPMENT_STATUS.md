# Estado de desarrollo de NOVA Browser

Actualizado el 17 de noviembre de 2026.

NOVA 0.2.0 es una base de Rust con tipos y políticas para navegación, perfiles,
pestañas y presión de memoria. La Misión 001 documentó los requisitos, el
modelo de amenazas, el protocolo de medición y la decisión de evaluar CEF.
Aún quedan por implementar el motor, la interfaz gráfica y la persistencia.

## Validación

La Misión 001 registró 21 pruebas unitarias. La compilación y la ejecución de
las pruebas siguen pendientes porque Cargo no está disponible en el equipo
donde se preparó la migración. Desde la raíz del repositorio, en un entorno
con Rust estable y rustfmt, ejecutar:

```sh
cargo fmt --check
cargo check
cargo test
```

## Próximos pasos

1. Registrar los resultados de las tres comprobaciones y corregir cualquier
   fallo del scaffold. Documentar la versión de Rust y añadir la licencia
   MIT referenciada por el manifiesto.
2. Para Codex Cloud, seleccionar el repositorio privado una vez conectado a
   GitHub y usar esas comprobaciones como línea base. El scaffold depende de
   serde y no requiere un motor ni perfiles locales para estas comprobaciones.
3. Ejecutar la Misión 002 en un entorno Windows preparado. Fijar una versión
   de CEF, ejecutar su ejemplo oficial y validar la integración de una
   ventana mínima, el aislamiento, la compatibilidad y el coste de
   mantenimiento. Registrar los resultados en ENGINE-SPIKE.md y ADR-0002.

Consultar MISSION-001-REPORT.md, AI_HANDOFF.md y ARCHITECTURE.md para el
alcance, los criterios de aceptación y las decisiones de la Misión 002.
