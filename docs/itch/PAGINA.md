# Página de itch.io — Echo Well (borrador, SIN publicar)

Todo el texto para copiar y pegar en la página de itch.io. Versión del juego: **v0.2.0**.
Cada campo indica en qué casilla del formulario de itch.io va.

## Datos generales

| Campo de itch.io | Valor |
|---|---|
| **Title** | Echo Well |
| **Project URL** | `echo-well` (queda `https://TU-USUARIO.itch.io/echo-well`) |
| **Short description or tagline** (ES) | Metroidvania 2D oscuro de huevos de dragón, con motor propio en C++ |
| **Short description or tagline** (EN) | A dark 2D metroidvania about dragon eggs, built on a custom C++ engine |
| **Classification** | Games |
| **Kind of project** | Downloadable |
| **Release status** | In development (es la v0.2.0; hay que decirlo en la descripción) |
| **Genre** | Platformer |
| **Pricing** | "$0 or donate" (**pagá lo que quieras**, mínimo 0). Precio sugerido: US$ 3 |
| **Tags** (máx. 10) | `metroidvania`, `pixel-art`, `2d`, `singleplayer`, `atmospheric`, `dark-fantasy`, `exploration`, `dragons`, `controller`, `indie` |
| **Community** | Comentarios activados |
| **Uploads** | `echo-well-windows-x86_64.zip` (Windows) y `echo-well-linux-x86_64.zip` (Linux), de la [release v0.2.0](https://github.com/federicocabrera1978-svg/echo-well-engine/releases/tag/v0.2.0) |
| **Cover image** | `assets/cover.png` (630×500) |
| **Screenshots** | `assets/screenshot_1.png` … `screenshot_6.png` (630×500) y `assets/gameplay.gif` (480×270, 5 s) |
| **Banner** (opcional, en *Edit theme*) | `assets/banner.png` (960×300) |
| **Apoyo** | Ko-fi: https://ko-fi.com/federicocabrera (ver "Descripción larga") |

Notas: no hay sistema de pago propio ni cuentas: el cobro lo configura Federico en itch.io (payouts). Mientras no esté
configurado, itch.io deja solo "No payments". El juego no tiene licencia abierta en el repo (todos los derechos
reservados); si se quiere otra cosa, es decisión de Federico y no se toca desde acá.

## Descripción corta (ES) — para el listado

Explorá un mundo de 40 salas, juntá 8 huevos de dragón y enfrentá al Wyrm. Metroidvania 2D pixel-art con motor propio.

## Descripción larga (ES) — pegar en *Description*

```markdown
# Echo Well

**Un metroidvania 2D de huevos de dragón, hecho desde cero con un motor propio en C++20.**

Un explorador con un farol y ocho huevos que alguien escondió en las profundidades. Bajá por El Pozo, cruzá Las Catacumbas,
sumergite en el Archivo, subí la Torre de los Ecos y enfrentá al Wyrm en su guarida. Cada habilidad que ganás te
deja volver a lugares que antes no podías alcanzar.

> **Versión 0.2.0 — en desarrollo.** El juego se puede terminar de principio a fin, pero todavía hay cosas por pulir.
> Si algo falla, contámelo en los comentarios.

## Qué vas a encontrar
- **Un mundo conectado de 40 salas**, con atajos que se abren desde el otro lado, puertas de un solo sentido, ascensores y viaje rápido entre santuarios.
- **Cuatro habilidades** que cambian cómo te movés: Doble Salto, Embestida (rompe muros agrietados), Trepar paredes y el Farol Revelador (muestra plataformas ocultas).
- **Backtracking con premio:** cada habilidad abre secretos en zonas que ya recorriste.
- **Jefes con patrones propios:** tres guardianes custodian los Sellos y, al final, el dragón Wyrm.
- **Tres personajes** con ventajas distintas: el Sr. del Farol, La Zarigüeya y El Castor.
- **Ocho huevos de dragón** con su propia historia. Con los ocho, final verdadero.
- **Mini-mapa, mapa expandido y diario** para llevar la cuenta de lo explorado.
- **Modo Desafío** (1 corazón) y cronómetro de speedrun, para rejugar.
- **Arte pixel-art a 320×180**, luces dinámicas, pasto que se mueve con la brisa, música y sonidos generados por el propio motor.
- **Gamepad** y controles configurables.

## Controles
| Acción | Teclado | Gamepad |
|---|---|---|
| Caminar | ← → o A D | stick o d-pad |
| Saltar (también doble salto) | Espacio, Z o ↑ | A, RB |
| Interactuar / hablar | E, X o ↓ | X, B |
| Embestida (al conseguirla) | E, X, K o Shift derecho | X, B |
| Agarrar / soltar cuerda | C o Shift izquierdo | LB, Y |
| Volver al último checkpoint | R | — |
| Reiniciar todo | mantener R | — |
| Mapa y viaje rápido | M o Tab | Back/Select |
| Diario de la Vigía | J | Y (dentro del mapa) |
| Pausa | Esc | Start |

Los controles se pueden cambiar desde el menú de pausa.

## Requisitos
- **Windows 10/11 (64 bits)** o **Linux x86_64** (glibc reciente, X11 o XWayland).
- Una placa con **OpenGL 3.3** o superior (cualquier GPU de los últimos ~10 años). Pide muy pocos recursos.
- Linux: `sudo apt install libgl1 libx11-6`. Sin GPU: `LIBGL_ALWAYS_SOFTWARE=1 ./echo_engine`.

## Cómo instalarlo
Descomprimí el zip y ejecutá `echo_engine.exe` (Windows) o `./echo_engine` (Linux, después de `chmod +x echo_engine`).
No hay instalador. La partida se guarda sola.

**Aviso sobre Windows:** el `.exe` no está firmado, así que SmartScreen puede mostrar una advertencia.
Elegí *Más información → Ejecutar de todos modos*. El código fuente está en
[GitHub](https://github.com/federicocabrera1978-svg/echo-well-engine) y cada release trae las sumas SHA-256 de los zips.

## Apoyá el proyecto
Echo Well es un proyecto de una sola persona. Si te gustó, podés pagar lo que quieras por la descarga (o nada),
o invitarme un café en [Ko-fi](https://ko-fi.com/federicocabrera). Gracias por jugar.

---
Hecho en Mendoza, Argentina, por Federico Cabrera.
```

## Descripción corta (EN) — for the listing

Explore a 40-room world, collect 8 dragon eggs and face the Wyrm. A pixel-art 2D metroidvania on a custom engine.

## Descripción larga (EN) — paste into *Description*

```markdown
# Echo Well

**A 2D dragon-egg metroidvania, built from scratch on a custom C++20 engine.**

A lantern-bearing explorer and eight eggs someone hid in the depths. Descend through the Well, cross the Catacombs,
dive into the Archive, climb the Tower of Echoes and face the Wyrm in its lair. Every ability you gain lets you
return to places you couldn't reach before.

> **Version 0.2.0 — work in progress.** The game can be finished from start to end, but it still needs polish.
> If something breaks, let me know in the comments. The game text is in Spanish for now.

## What's inside
- **A connected world of 40 rooms**: shortcuts that open from the other side, one-way doors, elevators and fast travel between shrines.
- **Four abilities** that change how you move: Double Jump, Dash (breaks cracked walls), Wall Climb and the Revealing Lantern (shows hidden platforms).
- **Backtracking that pays off**: each ability unlocks secrets in areas you already explored.
- **Bosses with their own patterns**: three guardians hold the Seals and, at the end, the dragon Wyrm.
- **Three characters** with different perks: the Lantern Keeper, the Opossum and the Beaver.
- **Eight dragon eggs**, each with its own story. Collect all eight for the true ending.
- **Minimap, expanded map and journal** to keep track of what you explored.
- **Challenge Mode** (1 heart) and a speedrun timer for replays.
- **320×180 pixel art**, dynamic lighting, grass swaying in the breeze, and music and sound effects generated by the engine itself.
- **Gamepad support** and rebindable controls.

## Controls
| Action | Keyboard | Gamepad |
|---|---|---|
| Move | ← → or A D | stick or d-pad |
| Jump (also double jump) | Space, Z or ↑ | A, RB |
| Interact / talk | E, X or ↓ | X, B |
| Dash (once unlocked) | E, X, K or right Shift | X, B |
| Grab / release rope | C or left Shift | LB, Y |
| Back to last checkpoint | R | — |
| Full restart | hold R | — |
| Map and fast travel | M or Tab | Back/Select |
| Watcher's journal | J | Y (inside the map) |
| Pause | Esc | Start |

Controls can be changed from the pause menu.

## Requirements
- **Windows 10/11 (64-bit)** or **Linux x86_64** (recent glibc, X11 or XWayland).
- A graphics card with **OpenGL 3.3** or newer (any GPU from the last ~10 years). Very light on resources.
- Linux: `sudo apt install libgl1 libx11-6`. No GPU: `LIBGL_ALWAYS_SOFTWARE=1 ./echo_engine`.

## Installing
Unzip and run `echo_engine.exe` (Windows) or `./echo_engine` (Linux, after `chmod +x echo_engine`).
There is no installer. Your progress is saved automatically.

**Windows note:** the `.exe` is not code-signed, so SmartScreen may show a warning.
Choose *More info → Run anyway*. The source is on
[GitHub](https://github.com/federicocabrera1978-svg/echo-well-engine) and every release lists the SHA-256 sums of the zips.

## Support the project
Echo Well is a one-person project. If you enjoyed it, pay what you want for the download (or nothing),
or buy me a coffee on [Ko-fi](https://ko-fi.com/federicocabrera). Thanks for playing.

---
Made in Mendoza, Argentina, by Federico Cabrera.
```

## Créditos y terceros

Motor propio (C++20, GLSL, física Verlet, agua con resortes de Hooke). Bibliotecas: GLFW (zlib), miniaudio (dominio público / MIT-0),
stb_image (dominio público / MIT). El arte y el audio se generan con scripts del repo (`tools/gen_atlas.py`, `tools/gen_sprites.py`) y el motor.
Los textos de las imágenes de portada usan la tipografía Pixelify Sans (SIL OFL), solo para los gráficos de promoción.

## Capturas y GIF

Se regeneran con `tools/itch_kit.py` (ver `docs/itch/PASOS.md`). El GIF graba el modo `--demo` (el personaje camina y salta
solo); no es una partida jugada. Si preferís un GIF jugado de verdad, grabalo con ScreenToGif/OBS y reemplazá `assets/gameplay.gif`
(itch.io acepta GIF de hasta 3 MB).
