# AutoLayout AI v0.5.0

Objetivo: GD 2.2091, Geode 6, Android ARM64.

## Implementado (sin compilar ni probar en el teléfono)
- Botón flotante AL arrastrable (oculto al jugar)
- Menú con pestañas; el color de acento sigue al estilo activo
- Generador: 6 dificultades, 5 largos, sección de nave opcional (capa de editor 98)
- Decoración: Infierno rojo y Hielo azul, densidad, 7 animaciones (capa 99)
- Biblioteca: importar .json o portapapeles, guardar la selección del editor, compartir, borrar
- Mezclador: colores de un estilo + formas de otro
- Imagen a arte (PNG/JPG, 16 colores)

Probado en PC: solo la lógica de generación y decoración (tests/core_test.cpp).

## Comprobar en el juego
- IDs de objetos usados (503 glow, 85/86 engranajes, 211 pixel) y propiedad 121 (sin colisión)
- Que el layout generado se pueda pasar en cada dificultad
- Animación Flota usa el grupo 990; colores usan canales 900-902 y 920-935

## Pendiente
- Administrador de versiones (viabilidad sin confirmar)
- Galería de decoraciones en línea
