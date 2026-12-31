# AutoLayout AI v0.12.0

Objetivo: GD 2.2091, Geode 6.0.0, Android ARM64.

## Etapa 6
- Menú nuevo con pestañas: Diseño (Layout, Decorar, Estilos, Mezclar), Dibujo, Arte, Texto, 3D, Efectos, Ajustes
- Dibujo: pincel, borrador, bote, 3 grosores, 12 colores, pintar todo, deshacer
- Arte: importar PNG/JPG/GIF, llenar, sin fondo, boceto, rotar, espejo, detalle, fps
- Texto pixel (A-Z, 0-9 y signos, sin Ñ ni acentos), negrita, cursiva, tamaño, color
- Objetos 3D: cubo, pirámide, esfera, diamante, con giro animado
- Efectos con triggers: Épico, Neón, Confeti, Calma, según BPM e intensidad
- Arte en la capa 97 (centro de la pantalla del editor), efectos en la capa 96

## Etapa 7
- Preview: bloques con relieve, sombra y resplandor, fondo con estrellas, animación de escaneo
- 3D: sombreado de 8 tonos, aristas luminosas; figuras nuevas: gema, estrella, dona
- Texto: 10 tipos de letra (Pixel, Redonda, Bloque, Digital, Contorno, 3D, Neón, Fuego, Cromo, Puntos)
- Menú: iconos en pestañas, apertura elástica, fondo animado, cometas en el borde, chispas, transiciones
- Los canales de color del arte ahora son 780-891

## Etapa 8
- Dibujo: línea, caja, círculo, relleno, simetría, rehacer, paleta de 112 colores
- Arte: 112 colores, tramado, detalle hasta 128, brillo/contraste/color, modo Neon, borde, voltear, quitar fondo con tolerancia
- 3D: 11 figuras (nuevas: corazón, cristal, planeta, nudo), estilos Sólido/Alambre/Neon, 3 tipos de giro, fps, pedestal animado
- Menú: selección deslizante, botones con relieve

## Etapa 9
- Sin límite de objetos (arte y decoración); más de 20000 pide confirmación
- Importar imágenes: detalle 48/96/160/256/320, tamaño en nivel x0.25/x0.5/x1, tramado apagado por defecto
- Archivos hasta 32 MB; cuadros de GIF hasta 2048 px
- Menú: barra lateral, cabecera con contador de objetos, color por sección, ajuste a la pantalla

## Etapa 10
- Generador de layouts nuevo (src/core/Layout.cpp): relieve, torres, plataformas, orbes, trampolines, túneles, sierras, nave, wave y ovni
- Temas Mixto, Sierras, Torres, Cueva; vista previa animada en el menú antes de colocar
- Tramos de cubo comprobados con una simulación aproximada de la física (vel. 1x); nave/ovni/wave se arman alrededor de una ruta libre
- Arreglos: línea de la cabecera cruzaba el contador; la pestaña Arte recalculaba la imagen en cada toque; GIF grandes daban lag

## Comprobado fuera del juego
Pruebas de la lógica (core_test, art_test) y revisión de sintaxis contra los headers de Geode 6.0.0.

## Sin probar en el juego
Apariencia del menú, dibujo táctil, teclado del texto, resultado del arte y los efectos.

## No incluido
- IA real (dibujo o inspiración con IA)
- Auto playtest y auto keyframes
- Fuentes personalizadas (TTF)
- Administrador de versiones y galería en línea

## Etapa 11
- 4 escenarios de decoración inspirados en las fotos: Cristal morado, Máquina oscura, Espinas de luz, Abismo rojo
  (figuras básicas de GD estiradas y giradas, con piel propia para bloques y picos)
- Menú Decorar: vista previa del escenario, galería de 4 miniaturas + "Más estilos", partículas animadas
- Estilos y Mezclar también muestran el escenario; JSON acepta "scene" (0..4)

Pendiente / sin probar:
- Nada probado dentro del juego ni compilado completo (solo revisión de sintaxis y pruebas de la lógica)
- Revisar en GD: tamaño de engranajes y brillos, escala X/Y, que la decoración no mate ni bloquee
- La vista previa del menú es aproximada
