# Changelog

Todos los cambios notables de Echo Well. Formato basado en [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/);
versiones con [SemVer](https://semver.org/lang/es/). Los números `#N` son pull requests del repo.

## [0.2.0] — 2026-12-05

De prototipo de 6 salas a **metroidvania de mundo único**, jugable de punta a punta.

### Agregado
- **Mundo único `world` (8×5 = 40 salas)** que conecta Las Catacumbas, La Guarida del Wyrm, el Archivo Sumergido y la Torre de los Ecos,
  con puertas de un solo sentido, ascensores, Pórtico de los Tres Sellos y Viaje Rápido entre Santuarios (#69, #78, #85, #93).
- **Habilidades:** Doble Salto (#46), Embestida/Dash con muros rompibles (#52), Trepar paredes / salto en pared (#70) y Farol Revelador con bloques espectrales (#79).
- **Backtracking:** cada habilidad abre un atajo o secreto en zonas ya recorridas, con un *eco* de la Vigía (#111–#114).
- **3 personajes** con ventajas propias: Sr. del Farol, La Zarigüeya y El Castor (#67, #87); protagonista pixel-art (#49).
- **Niveles y jefes:** Nivel 2 Las Catacumbas (#48), Nivel 3 con el dragón Wyrm (#53), Centinela del Archivo (#83), enemigos imp, bat y crustacean (#54, #81),
  cristales y palancas temporizadas (#80, #82).
- **Pantalla de final** con resumen y rango (#47), epílogo en el Nido Primordial y **final verdadero con los 8 huevos** (#71, #86).
- **Recompensas por huevos** (2/4/6/8: más corazones y Dash II) (#71, #87).
- **Mini-mapa** con salas ocultas, marcas y porcentaje (#68, #91), Mapa Expandido (M/Tab), Diario de la Vigía (J), banners de zona, avisos `[E]` (#95, #97, #98).
- **Cronómetro de speedrun** (T / `--timer`) y **Modo Desafío** (`--hard`, 1 corazón) (#96, #99, #101).
- **Diálogos y lore** en el mapa (sección `DIALOG`) con tono de calabozos y dragones (#50, #76).
- **Arte y ambiente:** fondos procedurales por sala (#45), tileset y fondos de fantasía oscura (#51, #77), pasto con brisa global e interacción (#60),
  iluminación con farol, antorchas, cristales y lava (#75), secuencia ordenada de victoria con efecto CRT (#59), música procedural por zona y pasos por suelo (#74).
- **Game feel:** coyote time, jump buffer, squash & stretch, polvo, estela de Dash (#72); hitstop y sacudida de cámara con opción `IMPACTO` (#73).
- **Gamepad** en Mapa y Diario (#100); opciones `BRISA` e `IMPACTO` en el menú de pausa.
- **Seguridad y CI:** Dependabot semanal, CodeQL para C++ (`security-extended`), fuzz del cargador de partidas guardadas con corpus v1–v5,
  secret scanning y push protection (#103–#110); acciones de GitHub fijadas por SHA (#106).
- **QA:** pase de QA headless (`docs/qa-2026-12.md`) y test de *soak* con entradas aleatorias (`soak_random`).
- Capturas automáticas de las 40 salas como artifact del CI (`fondos-salas`) (#65).

### Cambiado
- **Formato de partida guardada `save.ewsv` v5** (lee v1–v5): salas visitadas, reloj y Modo Desafío (#94, #101, #108).
  Los saves anteriores siguen cargando.
- `main.cpp` se partió en módulos testeables de `engine/game/` y las flechas guía salen de datos del mapa (#62, #63).
- Los capítulos sueltos `slice`, `level2` y `level3` siguen en el paquete para pruebas (`--map`); por defecto se arranca en `world`.
- Historia unificada en "calabozos y dragones" (#76).

### Corregido
- Flancos de salto retenidos entre frames y encierro en level2 (#56).
- Fondo casi negro del hub del nivel 2 (#61); flecha guía pegada al personaje (#66).
- Softlocks en zonas inferiores, ascensores bidireccionales, arena del Centinela y final prematuro (#84).
- Final con DESAFÍO en la pantalla de resultados (#102).

### Notas de distribución
- El `.exe` de Windows **no está firmado**: SmartScreen puede avisar ("Más información → Ejecutar de todos modos").
- Requiere OpenGL 3.3 o superior. En Linux: glibc reciente y X11 (o XWayland).

## [0.1.0] — 2026-11-20

Prototipo jugable para QA (#44): 6 salas en una sola cadena (`slice`) con agua Hooke y piletas que suben, cuerda con física Verlet,
plataformas móviles, gravedad invertida, boss de 3 pisotones, checkpoints y pinchos, menú de pausa, controles configurables, guardado con CRC,
SFX procedurales, gamepad, y paquetes portables para Linux y Windows como artifacts del CI.
