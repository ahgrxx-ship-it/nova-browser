# LIQUID ELEGANCE — Sistema de diseño (para Verde / PROJECT UNITY)

## 1. Paleta (obsidiana → plata)
- Obsidiana `#0B0D10` (fondo base)
- Grafito `#14171C` (superficies)
- Humo `#1C2026` (elevación 1)
- Borde `#2A2F37` (líneas)
- Plata `#C7CCD4` (texto primario)
- Plata tenue `#8A909B` (texto secundario)
- Acento plata-azul `#7FA6C9` (foco/activo, sobrio)
- Peligro `#C96A6A` (solo errores reales)

## 2. Tipografía
- Segoe UI Variable (nativa), sin fuentes externas.
- Título 14/600 · cuerpo 13/400 · secundario 12/400 · mínimo 11 (nunca <11).
- Jerarquía por peso y opacidad, no por tamaño extremo.

## 3. Menú principal (agrupado, no interminable)
Orden: Navegación · Zoom (− 100% +) · Pestañas · Historial · Favoritos ·
Descargas · Extensiones · Privacidad · Rendimiento · Configuración.
- Ancho fijo 260 px, filas 28 px, icono 16 px + etiqueta + atajo discreto.
- Radios 8 px, separadores 1 px `#2A2F37`, hover humo, foco anillo acento.
- Cierre: Escape, clic exterior, navegación. Teclado completo (↑↓ Enter Esc).
- Sin funciones simuladas; zoom con porcentaje real.

## 4. Sistema universal de menús
Mismos tokens (radio 8, margen 8, fila 28, icono 16, tipografía) para menú
principal, pestañas, contextual, favoritos, descargas, extensiones, permisos,
perfiles, historial, grupos y espacios. Corregir off-screen y DPI (escala por
factor, no por píxel fijo).

## 5. Iconos
- Vectoriales ligeros, trazo 1.5 px, tamaños 16/20, centrado óptico.
- Estados activo (acento) / deshabilitado (opacidad 40%).
- Brújula-diamante como identidad; sin emojis en producción.

## 6. Home premium
- Logo brújula-diamante centrado, buscador centrado (radio 10, foco acento).
- Accesos rápidos discretos (8 máx, monocromo), wallpaper opcional.
- Sin noticias/recomendaciones/tarjetas gigantes; sin sidebar; sin franjas negras.

## 7. Accesibilidad
- Contraste ≥ 4.5:1 texto, foco visible, teclado, movimiento reducido,
  escalado DPI, ventanas pequeñas (≥424×265 lógicas).

## 8. Rendimiento (Zero Active)
- Sin animaciones permanentes; actualizar paneles solo si están visibles.
- Reutilizar recursos; sin temporizadores gráficos de fondo.