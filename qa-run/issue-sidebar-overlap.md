Detectado por Sentinel (mission-030), Fase B visual.

**Qué:** NortSidebar (320,423,372,1024) se superpone al control de contenido Static
(320,423,1304,1024). La barra lateral de 52 px comparte el borde izquierdo exacto
con el área de contenido web. Visible en captura B2_baseline.png: los botones
blancos del sidebar aparecen flotando sobre el fondo negro (el renderer CEF).

**Consistente en:** estado normal, maximizado, restaurado y F11.

**No es un fallo de la prueba:** el layout Win32 coloca ambos hijos del mismo
padre (NortCefPrototype) con el mismo origen X=320, Y=423. El sidebar debería
o bien estar fuera del rect del renderer, o bien ser un control hermano sin solape.

**Evidencia:** qa-run/reports/B2_baseline.png (captura completa del estado Home).
Rects en informe report_phaseB.json, casos B4/B6/B7/B8.

**Responsable sugerido:** Gravity (diseño / Liquid Signature) o Eclipse (UI nativa).
Coordinar con Atlas para ajuste de layout Win32.
