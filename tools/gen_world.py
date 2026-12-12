#!/usr/bin/env python3
"""Genera el mapa unificado Metroidvania 8x5 `assets/maps/src/world.yaml`.

Uso:
  python3 tools/gen_world.py -o assets/maps/src/world.yaml
  python3 tools/gen_world.py --check assets/maps/src/world.yaml

Estructura 8x5 chunks (320x115 tiles = 2560x920 px, 40 pantallas):
  - Fila cy=0 (Zona 1: El Pozo, cx=0..7): recorrido de slice.yaml sin `goal`, con el
    atajo de Zona 3 en la alcoba de (1,0), el eje del ascensor de Zona 2 en (6,0), y
    el pozo de caída tras boss_pozo en (7,0) hacia la pileta de (7,1).
  - Zona 2 (Las Catacumbas, cx=4..7, cy=1..2): espejo horizontal de level2.yaml con
    sw_elev_cat + elev_cat_pozo en (6,1)->(6,0) y owd_wyrm_cat_l en (3,2)<->(4,2).
  - Zona 3 (La Guarida del Wyrm, cx=0..3, cy=1..2): progresión derecha->izquierda
    desde door_boss2 (x=1280) hasta el jefe final `wyrm` y `goal` en (0,1), además del
    atajo directo elev_wyrm_pozo + owd_wyrm_pozo en (1,1)<->(1,0).
  - Zona 4 (Archivo Sumergido, cy=3, cx=0..7): corredor acuático bajo la Guarida,
    con el pozo D1 desde el Santuario (1,2), piletas, checkpoints y lore.
  - Zona 5 (Torre de los Ecos, cy=4, cx=0..7): campanario profundo bajo el Archivo,
    con el pozo D2 desde (7,3), checkpoint y lore.
  - Pase de backtracking (`add_backtracking`): atajos y secretos que abre cada habilidad.
    REGLA: sus entidades van SIEMPRE al final de `entities:` (los saves guardan un bit por entidad
    en orden; ver `kLegacyEntities` en tests/world_test.cpp). Sus lore `eco_*` cuentan en el Diario.
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path


def r(layer: str, x: int, y: int, w: int, h: int, tile: int) -> str:
    return f"  - {{layer: {layer:4s}, x: {x:<3d}, y: {y:<2d}, w: {w:<3d}, h: {h:<2d}, tile: {tile}}}"


def ent(name: str, etype: str, x: int, y: int, extra: str = "") -> str:
    tail = f", {extra}" if extra else ""
    return f"  - {{name: {name}, type: {etype}, x: {x}, y: {y}{tail}}}"


def dlg(entity: str, trigger: str, speaker: str, text: str) -> str:
    return f'  - {{entity: {entity}, trigger: {trigger}, speaker: "{speaker}", text: "{text}"}}'


def add_backtracking(rects: list[str], entities: list[str], links: list[str], dialogs: list[str]) -> None:
    """Pase de backtracking: una sección por habilidad (doble salto, dash, trepar, Farol)."""
    # --- Doble Salto: Eco de la Primera Nidada, repisa alta del cuarto inicial (0,0) ---
    # La repisa queda a 56 px del piso (tile y=13): un salto simple sube ~39 px, con Doble Salto sobra.
    rects += [
        "",
        "  # --- Backtracking / Doble Salto: repisa alta del cuarto inicial (tx=6..11, ty=13) ---",
        r("COL", 6, 13, 6, 1, 3),
        r("VIS", 6, 13, 6, 1, 5),
    ]
    entities += [
        "# Backtracking",
        ent("eco_primera_nidada", "lore", 72, 96),
    ]
    dialogs += [
        dlg("eco_primera_nidada", "interact", "ECO DE LA PRIMERA NIDADA",
            "ANTES DE LA ORDEN, ESTE POZO/ERA UN NIDO DE DRAGONES.|LOS HUEVOS NO SON PIEDRAS:/SON CRIAS DORMIDAS BAJO ORO.|TU LLAMA ES LA PRIMERA QUE/LAS ESCUCHA EN SIGLOS."),
    ]

    # --- Dash: Atajo de las Brasas, Archivo Sumergido (7,3) -> Catacumbas (7,2) ---
    # Un ascensor (hueco en el piso de (7,2), tiles x=315..317, y=66..68) comunica la Boveda Este del Archivo con una
    # alcoba cerrada al este del Doble Salto. Abajo queda tras un muro agrietado (solo el Dash lo rompe); arriba la
    # alcoba se abre solo desde adentro (owd_brasa), asi no hay forma de entrar al Archivo antes de tiempo ni de
    # quedar encerrado. El hueco del piso nunca da a la sala principal.
    rects += [
        "",
        "  # --- Backtracking / Dash: Atajo de las Brasas (alcoba tx=312..318 en (7,2); nicho tx=312..318 en (7,3)) ---",
        # Hueco del ascensor en el piso de (7,2) / techo de (7,3)
        r("COL", 315, 66, 3, 3, 0),
        r("VIS", 315, 66, 3, 3, 0),
        # Alcoba de (7,2): muro cerrado sobre owd_brasa (rows 49..62) hasta el techo
        r("COL", 312, 49, 1, 14, 1),
        r("VIS", 312, 49, 1, 14, 17),
        # Nicho de (7,3): se libera la punta de la repisa (313..314, ty=78) y se cierra con un muro hasta el techo;
        # abajo (ty=86..88) lo tapa brk_brasa (muro agrietado)
        r("COL", 313, 78, 2, 1, 0),
        r("VIS", 313, 78, 2, 1, 0),
        r("COL", 312, 69, 1, 17, 1),
        r("VIS", 312, 69, 1, 17, 17),
    ]
    entities += [
        ent("owd_brasa", "one_way_door", 2496, 504),
        ent("brk_brasa", "break_wall", 2496, 688),
        ent("elev_brasa", "elevator", 2520, 528, "w: 3, h: 1, to_x: 2520, to_y: 704, speed: 56, pause: 0.5, tile: 6"),
        ent("eco_brasa", "lore", 2514, 520),
    ]
    dialogs += [
        dlg("eco_brasa", "interact", "ECO DEL ATAJO DE BRASAS",
            "POR ESTE ASCENSOR LA ORDEN/BAJABA LAS NIDADAS AL ARCHIVO.|TRAS UN MURO AGRIETADO LAS/OCULTO: SOLO LA BRASA LO ROMPE|AHORA EL CAMINO TE LLEVA/DE VUELTA A LAS CATACUMBAS."),
    ]

    # --- Trepar: Torre de las Garras, cuarto inicial (0,0), junto al muro de la camara secreta ---
    # Una chimenea nueva (tx=20..22) comparte el muro izquierdo existente (tx=19, ty=1..15) con la de la camara del
    # huevo; el pilar derecho (tx=23, ty=4..16) deja 3 tiles libres abajo (ty=17..19) para entrar. Arriba, una repisa
    # (tx=23..29, ty=4) a 128 px del piso: ni el Doble Salto ni el Dash llegan, solo se sube alternando paredes.
    rects += [
        "",
        "  # --- Backtracking / Trepar: Torre de las Garras (pilar tx=23, repisa tx=23..29 en ty=4) ---",
        r("COL", 23, 4, 1, 13, 1),
        r("VIS", 23, 4, 1, 13, 15),
        r("COL", 24, 4, 6, 1, 3),
        r("VIS", 24, 4, 6, 1, 5),
    ]
    entities += [
        ent("eco_garras", "lore", 208, 24),
    ]
    dialogs += [
        dlg("eco_garras", "interact", "ECO DE LAS GARRAS",
            "LAS CRIAS TREPABAN ESTOS MUROS/ANTES DE DORMIR BAJO ORO.|CADA HUEVO GUARDA UNA LLAMA:/LA TUYA LAS DESPIERTA.|ARRIBA SOLO ESTAN VOS/Y EL VIENTO DEL POZO."),
    ]

    # --- Farol Revelador: Escalera Espectral de la Esclusa Olvidada (0,3), a la vista de quien sube por el Eje Espectral ---
    # Tres bloques espectrales (3x1) zigzaguean hasta una repisa a 120 px del piso (superficie y=592, tx=36..38, ty=74).
    # La repisa se ve desde el piso pero los bloques son fantasmas sin el Farol: con Doble Salto (78 px) no alcanza.
    rects += [
        "",
        "  # --- Backtracking / Farol: repisa alta de la Esclusa Olvidada (tx=36..38, ty=74) ---",
        r("COL", 36, 74, 3, 1, 3),
        r("VIS", 36, 74, 3, 1, 5),
    ]
    entities += [
        ent("rb_farol_a", "reveal_block", 256, 680),
        ent("rb_farol_b", "reveal_block", 288, 648),
        ent("rb_farol_c", "reveal_block", 256, 616),
        ent("eco_farol", "lore", 296, 584),
        ent("boss_pepe", "boss_pepe", 2400, 880),
        ent("sw_arcos", "switch", 1016, 640),
        ent("door_arcos", "door", 1248, 688),
        ent("sw_presa_timed", "timed_switch", 1432, 640),
        ent("door_presa", "door", 1504, 688),
        ent("sw_sombras", "switch", 1832, 848),
        ent("door_sombras", "door", 1752, 872),
    ]
    links += [
        "  - {from: sw_arcos,       to: door_arcos}",
        "  - {from: sw_presa_timed, to: door_presa}",
        "  - {from: sw_sombras,     to: door_sombras}",
    ]
    dialogs += [
        dlg("eco_farol", "interact", "ECO DEL FAROL",
            "LA LLAMA NO SOLO ALUMBRA:/DESPIERTA LA PIEDRA ESPECTRAL.|LA ORDEN ESCONDIO SUS NIDOS/DONDE NINGUN OJO LLEGARA.|EL ORO SOLO RESPONDE/A QUIEN LLEVA LA LLAMA."),
    ]


def build_world_yaml() -> str:
    rects: list[str] = []
    entities: list[str] = []
    links: list[str] = []
    ropes: list[str] = []
    water: list[str] = []
    backdrops: list[str] = []
    dialogs: list[str] = []
    guides: list[str] = []

    # --- Estructura global 8x5 (320x115 tiles) ---
    rects += [
        "# Estructura general 8x5 (320x115 tiles = 2560x920 px)",
        r("COL", 0, 20, 320, 6, 1),
        r("VIS", 0, 20, 320, 3, 17),
        r("VIS", 0, 23, 320, 3, 15),
        r("COL", 0, 43, 320, 6, 1),
        r("VIS", 0, 43, 320, 3, 17),
        r("VIS", 0, 46, 320, 3, 15),
        r("COL", 0, 66, 320, 3, 1),
        r("VIS", 0, 66, 320, 3, 17),
        # Zonas nuevas: Archivo Sumergido (cy=3) y Torre de los Ecos (cy=4)
        r("COL", 0, 89, 320, 6, 1),
        r("VIS", 0, 89, 320, 3, 17),
        r("VIS", 0, 92, 320, 3, 15),
        r("COL", 0, 112, 320, 3, 1),
        r("VIS", 0, 112, 320, 3, 17),
        r("COL", 0, 0, 1, 115, 1),
        r("VIS", 0, 0, 1, 115, 17),
        r("COL", 319, 0, 1, 115, 1),
        r("VIS", 319, 0, 1, 115, 17),
    ]

    # --- Zona 1 (cy = 0, cx = 0..7): El Pozo (slice con conectores de mundo) ---
    rects += [
        "",
        "  # --- Zona 1 (cy=0): El Pozo ---",
        # Paredes entre salas 3/4, 4/5 y 5/6
        r("COL", 279, 0, 1, 17, 1),
        r("VIS", 279, 0, 1, 17, 17),
        r("COL", 239, 0, 1, 17, 1),
        r("VIS", 239, 0, 1, 17, 17),
        r("COL", 199, 8, 1, 15, 1),
        r("VIS", 199, 8, 1, 15, 17),
        # Chunk (0,0): pileta inicial y cámara secreta superior (chimenea x=128..152)
        r("META", 29, 17, 8, 3, 2),
        r("COL", 28, 17, 1, 3, 1),
        r("VIS", 28, 17, 1, 3, 17),
        r("COL", 37, 17, 1, 3, 1),
        r("VIS", 37, 17, 1, 3, 17),
        r("COL", 4, 1, 16, 1, 1),
        r("VIS", 4, 1, 16, 1, 15),
        r("COL", 4, 2, 1, 4, 1),
        r("VIS", 4, 2, 1, 4, 15),
        r("COL", 4, 6, 12, 1, 3),
        r("VIS", 4, 6, 12, 1, 5),
        r("COL", 15, 7, 1, 9, 1),
        r("VIS", 15, 7, 1, 9, 15),
        r("COL", 19, 1, 1, 15, 1),
        r("VIS", 19, 1, 1, 15, 15),
        # Chunk (1,0): pared alta con atajo inferior owd_wyrm_pozo (tx=51, ty=17..19) y eje elev_wyrm_pozo (tx=60..62)
        r("COL", 50, 8, 2, 9, 1),
        r("VIS", 50, 8, 2, 9, 17),
        r("COL", 52, 8, 49, 1, 3),
        r("VIS", 52, 8, 49, 1, 5),
        r("COL", 60, 20, 3, 6, 0),
        r("VIS", 60, 20, 3, 6, 0),
        r("VIS", 44, 4, 2, 16, 9),
        r("VIS", 108, 0, 2, 8, 21),
        r("FG", 104, 0, 4, 6, 13),
        # Chunk (2,0): hueco y foso de pinchos
        r("COL", 78, 8, 4, 1, 0),
        r("VIS", 78, 8, 4, 1, 0),
        r("COL", 76, 9, 1, 11, 1),
        r("VIS", 76, 9, 1, 11, 17),
        r("COL", 92, 9, 1, 11, 1),
        r("VIS", 92, 9, 1, 11, 17),
        r("META", 76, 19, 17, 2, 4),
        r("VIS", 77, 20, 15, 1, 11),
        # Chunk (3,0): cisterna inundable
        r("COL", 100, 9, 1, 11, 1),
        r("VIS", 100, 9, 1, 11, 17),
        r("COL", 141, 9, 1, 5, 1),
        r("VIS", 141, 9, 1, 5, 17),
        r("META", 101, 17, 40, 3, 2),
        r("COL", 142, 8, 24, 1, 3),
        r("VIS", 142, 8, 24, 1, 5),
        # Chunk (4,0): sala del huevo del pozo
        r("COL", 170, 8, 2, 12, 1),
        r("VIS", 170, 8, 2, 12, 17),
        r("COL", 172, 8, 27, 1, 3),
        r("VIS", 172, 8, 27, 1, 5),
        r("VIS", 184, 9, 2, 11, 9),
        # Chunk (5,0): plataformas móviles
        r("COL", 200, 8, 6, 1, 3),
        r("VIS", 200, 8, 6, 1, 5),
        r("COL", 223, 8, 3, 12, 1),
        r("VIS", 223, 8, 3, 12, 17),
        r("META", 200, 19, 29, 2, 4),
        r("VIS", 200, 20, 23, 1, 11),
        r("VIS", 226, 20, 3, 1, 11),
        # Chunk (6,0): gravedad invertida + eje de elev_cat_pozo (tx=241..243) antes de flip_up
        r("COL", 240, 0, 16, 3, 1),
        r("VIS", 240, 0, 16, 3, 15),
        r("COL", 268, 0, 11, 3, 1),
        r("VIS", 268, 0, 11, 3, 15),
        r("META", 256, 0, 12, 3, 4),
        r("COL", 241, 20, 3, 6, 0),
        r("VIS", 241, 20, 3, 6, 0),
        r("META", 249, 19, 22, 2, 4),
        r("VIS", 249, 20, 22, 1, 11),
        # Chunk (7,0): arena boss_pozo y caída a (7,1) tras door_boss1 (tx=311..314)
        r("COL", 310, 0, 1, 17, 1),
        r("VIS", 310, 0, 1, 17, 15),
        r("VIS", 286, 4, 2, 16, 9),
        r("VIS", 304, 4, 2, 16, 9),
        r("COL", 311, 20, 4, 6, 0),
        r("VIS", 311, 20, 4, 6, 0),
        r("COL", 315, 0, 4, 43, 1),
        r("VIS", 315, 0, 4, 43, 17),
    ]

    # --- Zona 2 (cx = 4..7, cy = 1..2): Las Catacumbas (espejo de level2) ---
    rects += [
        "",
        "  # --- Zona 2 (cx=4..7, cy=1..2): Las Catacumbas ---",
        # Chunk (7,1): Entrada Catacumbas + pileta bajo boss_pozo + repisa egg_cat_1
        r("COL", 308, 40, 1, 3, 1),
        r("VIS", 308, 40, 1, 3, 17),
        r("META", 309, 40, 6, 3, 2),
        r("COL", 292, 35, 12, 1, 3),
        r("VIS", 292, 35, 12, 1, 5),
        r("VIS", 295, 26, 2, 9, 9),
        r("VIS", 300, 26, 2, 9, 9),
        r("COL", 279, 26, 1, 14, 1),
        r("VIS", 279, 26, 1, 14, 15),
        # Chunk (6,1): Bóveda Central / Hub + pozo a (6,2) + eje elev_cat_pozo (tx=241..243)
        r("COL", 259, 43, 10, 6, 0),
        r("VIS", 259, 43, 10, 6, 0),
        r("COL", 255, 35, 1, 5, 1),
        r("VIS", 255, 35, 1, 5, 15),
        r("COL", 244, 35, 12, 1, 3),
        r("VIS", 244, 35, 12, 1, 5),
        r("COL", 240, 35, 1, 1, 3),
        r("VIS", 240, 35, 1, 1, 5),
        r("COL", 240, 26, 1, 6, 1),
        r("VIS", 240, 26, 1, 6, 15),
        r("COL", 240, 35, 1, 8, 1),
        r("VIS", 240, 35, 1, 8, 15),
        # Chunk (6,2): El Foso + pileta de agua + escalones de retorno con Doble Salto
        r("COL", 258, 63, 1, 3, 1),
        r("VIS", 258, 63, 1, 3, 17),
        r("COL", 269, 63, 1, 3, 1),
        r("VIS", 269, 63, 1, 3, 17),
        r("META", 259, 63, 10, 3, 2),
        r("COL", 240, 58, 18, 1, 3),
        r("VIS", 240, 58, 18, 1, 5),
        r("COL", 259, 51, 6, 1, 3),
        r("VIS", 259, 51, 6, 1, 5),
        # Chunk (7,2): Cisterna del Altar (rel_double_jump + cuerda sobre pinchos)
        r("COL", 279, 49, 1, 14, 1),
        r("VIS", 279, 49, 1, 14, 15),
        r("COL", 295, 66, 3, 1, 0),
        r("VIS", 295, 66, 3, 1, 0),
        r("META", 295, 66, 3, 2, 4),
        r("VIS", 295, 67, 3, 1, 11),
        r("VIS", 310, 51, 2, 15, 9),
        # Chunk (5,2): Galería Subterránea (plat_crypt2 sobre pinchos)
        r("COL", 240, 49, 1, 6, 1),
        r("VIS", 240, 49, 1, 6, 15),
        r("COL", 240, 58, 1, 8, 1),
        r("VIS", 240, 58, 1, 8, 15),
        r("COL", 233, 58, 7, 8, 1),
        r("VIS", 233, 58, 7, 8, 17),
        r("COL", 200, 58, 8, 8, 1),
        r("VIS", 200, 58, 8, 8, 17),
        r("META", 208, 65, 25, 2, 4),
        r("VIS", 208, 66, 25, 1, 11),
        r("COL", 200, 49, 1, 6, 1),
        r("VIS", 200, 49, 1, 6, 15),
        # Chunk (4,2): Santuario Profundo (sw_sanctum2, egg_cat_2, rel_dash) + owd_wyrm_cat_l en tx=160
        r("COL", 193, 58, 7, 8, 1),
        r("VIS", 193, 58, 7, 8, 17),
        r("COL", 190, 62, 3, 4, 1),
        r("VIS", 190, 62, 3, 4, 17),
        r("COL", 166, 58, 16, 1, 3),
        r("VIS", 166, 58, 16, 1, 5),
        r("VIS", 173, 59, 2, 7, 9),
        r("COL", 160, 49, 1, 14, 1),
        r("VIS", 160, 49, 1, 14, 15),
        # Chunk (5,1): Galería Invertida
        r("COL", 234, 35, 6, 1, 3),
        r("VIS", 234, 35, 6, 1, 5),
        r("META", 210, 42, 14, 2, 4),
        r("VIS", 210, 43, 14, 1, 11),
        r("COL", 200, 26, 1, 14, 1),
        r("VIS", 200, 26, 1, 14, 15),
        # Chunk (4,1): Cámara del Guardián (boss_catacomb -> door_boss2 en x=1280)
        r("VIS", 188, 27, 2, 16, 9),
        r("VIS", 172, 27, 2, 16, 9),
        r("COL", 160, 26, 1, 14, 1),
        r("VIS", 160, 26, 1, 14, 15),
    ]

    # --- Zona 3 (cx = 0..3, cy = 1..2): La Guarida del Wyrm ---
    rects += [
        "",
        "  # --- Zona 3 (cx=0..3, cy=1..2): La Guarida del Wyrm ---",
        # Chunk (3,1): Umbral del Wyrm (wall_entry3, ck_abismo3, egg_wyrm_1, pozo a (3,2))
        r("COL", 148, 26, 1, 14, 1),
        r("VIS", 148, 26, 1, 14, 15),
        r("COL", 140, 43, 6, 1, 0),
        r("VIS", 140, 43, 6, 1, 0),
        r("META", 140, 43, 6, 2, 4),
        r("VIS", 140, 44, 6, 1, 11),
        r("COL", 128, 35, 8, 1, 3),
        r("VIS", 128, 35, 8, 1, 5),
        r("COL", 124, 43, 4, 6, 0),
        r("VIS", 124, 43, 4, 6, 0),
        r("COL", 119, 26, 1, 14, 1),
        r("VIS", 119, 26, 1, 14, 15),
        # Chunk (3,2): Corredor inferior + pileta bajo (3,1) + escalones retorno + owd_wyrm_cat_l + repisa este
        r("COL", 122, 63, 1, 3, 1),
        r("VIS", 122, 63, 1, 3, 17),
        r("COL", 129, 63, 1, 3, 1),
        r("VIS", 129, 63, 1, 3, 17),
        r("META", 123, 63, 6, 3, 2),
        r("COL", 120, 58, 3, 1, 3),
        r("VIS", 120, 58, 3, 1, 5),
        r("COL", 129, 51, 5, 1, 3),
        r("VIS", 129, 51, 5, 1, 5),
        r("COL", 140, 58, 12, 1, 3),
        r("VIS", 140, 58, 12, 1, 5),
        r("VIS", 145, 59, 2, 7, 9),
        r("COL", 119, 49, 1, 14, 1),
        r("VIS", 119, 49, 1, 14, 15),
        # Chunk (2,1): Abismo & Puentes (plat_wyrm sobre pinchos, pozo a (2,2), door_wyrm_seal)
        r("COL", 97, 43, 15, 1, 0),
        r("VIS", 97, 43, 15, 1, 0),
        r("META", 97, 43, 15, 2, 4),
        r("VIS", 97, 44, 15, 1, 11),
        r("COL", 91, 38, 5, 1, 3),
        r("VIS", 91, 38, 5, 1, 5),
        r("COL", 85, 43, 6, 6, 0),
        r("VIS", 85, 43, 6, 6, 0),
        r("COL", 80, 35, 5, 1, 3),
        r("VIS", 80, 35, 5, 1, 5),
        r("COL", 80, 26, 1, 6, 1),
        r("VIS", 80, 26, 1, 6, 15),
        r("COL", 80, 35, 1, 8, 1),
        r("VIS", 80, 35, 1, 8, 15),
        # Chunk (2,2): Pozo Invertido (pileta + escalones retorno + pinchos invertidos + wall_secret3)
        r("COL", 82, 63, 1, 3, 1),
        r("VIS", 82, 63, 1, 3, 17),
        r("COL", 91, 63, 1, 3, 1),
        r("VIS", 91, 63, 1, 3, 17),
        r("META", 83, 63, 8, 3, 2),
        r("COL", 81, 58, 4, 1, 3),
        r("VIS", 81, 58, 4, 1, 5),
        r("COL", 88, 51, 4, 1, 3),
        r("VIS", 88, 51, 4, 1, 5),
        r("META", 96, 65, 15, 2, 4),
        r("VIS", 96, 66, 15, 1, 11),
        r("COL", 80, 49, 1, 14, 1),
        r("VIS", 80, 49, 1, 14, 15),
        # Chunk (1,2): Santuario del Wyrm (imp_santuario, sw_seal3, lore_wyrm, egg_wyrm_2)
        r("COL", 43, 58, 13, 1, 3),
        r("VIS", 43, 58, 13, 1, 5),
        r("VIS", 48, 59, 2, 7, 9),
        r("COL", 40, 49, 1, 14, 1),
        r("VIS", 40, 49, 1, 14, 15),
        # Chunk (0,2): Cámara lateral / puente antiguo sobre abismo de pinchos
        r("COL", 10, 66, 18, 1, 0),
        r("VIS", 10, 66, 18, 1, 0),
        r("META", 10, 66, 18, 2, 4),
        r("VIS", 10, 67, 18, 1, 11),
        r("COL", 10, 62, 18, 1, 3),
        r("VIS", 10, 62, 18, 1, 5),
        r("VIS", 14, 63, 2, 4, 9),
        r("VIS", 22, 63, 2, 4, 9),
        # Chunk (1,1): Atajo directo a Zona 1 + Pórtico de los Tres Sellos (tx=40, 43, 46)
        r("COL", 74, 35, 6, 1, 3),
        r("VIS", 74, 35, 6, 1, 5),
        r("COL", 46, 26, 1, 14, 1),
        r("VIS", 46, 26, 1, 14, 15),
        r("COL", 43, 26, 1, 14, 1),
        r("VIS", 43, 26, 1, 14, 15),
        r("COL", 40, 26, 1, 14, 1),
        r("VIS", 40, 26, 1, 14, 15),
        # Chunk (0,1): Arena del Wyrm + door_wyrm_exit + goal
        r("COL", 34, 36, 5, 1, 3),
        r("VIS", 34, 36, 5, 1, 5),
        r("VIS", 14, 27, 2, 16, 9),
        r("VIS", 29, 27, 2, 16, 9),
        r("COL", 7, 26, 1, 14, 1),
        r("VIS", 7, 26, 1, 14, 15),
        r("META", 2, 40, 4, 3, 3),
    ]

    # --- Zona 4 (cy=3): Archivo Sumergido + Zona 5 (cy=4): Campanario Hundido ---
    rects += [
        "",
        "  # --- Zonas nuevas (cy=3 Aqueduct, cy=4 Tower) ---",
        # Eje de ascensor elev_archivo en (1,2)->(1,3) (tiles 72..74, y 66..68)
        r("COL", 72, 66, 3, 3, 0),
        r("VIS", 72, 66, 3, 3, 0),
        # Pozo D1: descenso (1,2) -> (1,3) por el piso del Santuario (tiles 52..54, y 66..68)
        r("COL", 52, 66, 3, 3, 0),
        r("VIS", 52, 66, 3, 3, 0),
        # Chimenea de Pozo D1 (muros guía 24 px para Wall-Climb en tx=51 ty=69..81 y tx=55 ty=69..84)
        r("COL", 51, 69, 1, 13, 1),
        r("VIS", 51, 69, 1, 13, 17),
        r("COL", 55, 69, 1, 16, 1),
        r("VIS", 55, 69, 1, 16, 17),
        # Eje de ascensor elev_torre en (6,3)->(6,4) (tiles 275..277, y 89..94)
        r("COL", 275, 89, 3, 6, 0),
        r("VIS", 275, 89, 3, 6, 0),
        # Pozo D2: descenso (7,3) -> (7,4) (tiles 284..286, y 89..94)
        r("COL", 284, 89, 3, 6, 0),
        r("VIS", 284, 89, 3, 6, 0),
        # Chimenea de Pozo D2 (muros guía 24 px para Wall-Climb en tx=283 ty=95..107 y tx=287 ty=95..108)
        r("COL", 283, 95, 1, 13, 1),
        r("VIS", 283, 95, 1, 13, 17),
        r("COL", 287, 95, 1, 14, 1),
        r("VIS", 287, 95, 1, 14, 17),
        # --- Archivo Sumergido (cy=3) ---
        # Chunk (0,3): Esclusa Olvidada del Oeste + Eje Espectral desde (0,4) + pileta oeste
        r("META", 10, 86, 8, 3, 2),
        r("COL", 9, 86, 1, 3, 1),
        r("VIS", 9, 86, 1, 3, 17),
        r("COL", 18, 86, 1, 3, 1),
        r("VIS", 18, 86, 1, 3, 17),
        r("COL", 4, 80, 14, 1, 1),
        r("VIS", 4, 80, 14, 1, 5),
        r("VIS", 6, 81, 2, 5, 9),
        r("COL", 23, 89, 7, 6, 0),
        r("VIS", 23, 89, 7, 6, 0),
        r("COL", 23, 93, 3, 1, 1),
        r("VIS", 23, 93, 3, 1, 5),
        r("COL", 39, 69, 1, 17, 1),
        r("VIS", 39, 69, 1, 17, 15),
        # Chunk (1,3): Pileta W1 bajo D1 + pasarela superior
        r("META", 52, 86, 9, 3, 2),
        r("COL", 51, 86, 1, 3, 1),
        r("VIS", 51, 86, 1, 3, 17),
        r("COL", 61, 86, 1, 3, 1),
        r("VIS", 61, 86, 1, 3, 17),
        r("COL", 63, 82, 8, 1, 3),
        r("VIS", 63, 82, 8, 1, 5),
        r("VIS", 66, 83, 2, 6, 9),
        # Chunk (2,3): Cámara del Cristal (muro tx=100 + repisas escalonadas)
        r("COL", 100, 69, 1, 17, 1),
        r("VIS", 100, 69, 1, 17, 15),
        r("COL", 84, 82, 10, 1, 3),
        r("VIS", 84, 82, 10, 1, 5),
        r("VIS", 88, 83, 2, 6, 9),
        r("COL", 105, 81, 10, 1, 3),
        r("VIS", 105, 81, 10, 1, 5),
        r("VIS", 109, 82, 2, 7, 9),
        # Chunk (3,3): Los Arcos Sumergidos (foso central + arcos elevados + puzzle sw_arcos/door_arcos)
        r("COL", 130, 89, 18, 1, 0),
        r("VIS", 130, 89, 18, 1, 0),
        r("META", 130, 89, 18, 2, 4),
        r("VIS", 130, 90, 18, 1, 11),
        r("COL", 124, 81, 8, 1, 3),
        r("VIS", 124, 81, 8, 1, 5),
        r("VIS", 126, 82, 2, 7, 9),
        r("COL", 147, 81, 8, 1, 3),
        r("VIS", 147, 81, 8, 1, 5),
        r("VIS", 151, 82, 2, 7, 9),
        r("COL", 156, 72, 1, 14, 1),
        r("VIS", 156, 72, 1, 14, 15),
        # Chunk (4,3): La Gran Presa (aliviadero con pinchos + estribos + puente superior)
        r("COL", 174, 89, 12, 1, 0),
        r("VIS", 174, 89, 12, 1, 0),
        r("META", 174, 89, 12, 2, 4),
        r("VIS", 174, 90, 12, 1, 11),
        r("COL", 171, 85, 3, 4, 1),
        r("VIS", 171, 85, 3, 4, 15),
        r("COL", 188, 72, 1, 14, 1),
        r("VIS", 188, 72, 1, 14, 15),
        r("COL", 176, 81, 8, 1, 3),
        r("VIS", 176, 81, 8, 1, 5),
        r("COL", 186, 85, 3, 4, 1),
        r("VIS", 186, 85, 3, 4, 15),
        r("VIS", 164, 75, 2, 14, 9),
        r("VIS", 194, 75, 2, 14, 9),
        # Chunk (5,3) y (6,3): Arena del Centinela + pileta W2 + cierre tx=248 + santuario
        r("META", 204, 86, 6, 3, 2),
        r("COL", 203, 86, 1, 3, 1),
        r("VIS", 203, 86, 1, 3, 17),
        r("COL", 210, 86, 1, 3, 1),
        r("VIS", 210, 86, 1, 3, 17),
        r("VIS", 224, 73, 2, 16, 9),
        r("VIS", 242, 73, 2, 16, 9),
        r("COL", 248, 69, 1, 17, 1),
        r("VIS", 248, 69, 1, 17, 15),
        r("VIS", 256, 75, 2, 14, 9),
        r("VIS", 268, 75, 2, 14, 9),
        r("COL", 255, 82, 14, 1, 3),
        r("VIS", 255, 82, 14, 1, 5),
        # Chunk (7,3): Bóveda Este del Archivo
        r("COL", 294, 82, 10, 1, 3),
        r("VIS", 294, 82, 10, 1, 5),
        r("VIS", 298, 83, 2, 6, 9),
        r("COL", 306, 78, 9, 1, 3),
        r("VIS", 306, 78, 9, 1, 5),
        # --- Campanario Hundido (cy=4) ---
        # Chunk (0,4): Santuario de la Llama Reveladora + escalón derecho bajo eje espectral
        r("COL", 15, 108, 4, 4, 1),
        r("VIS", 15, 108, 4, 4, 17),
        r("COL", 3, 104, 12, 8, 1),
        r("VIS", 3, 104, 12, 8, 15),
        r("VIS", 5, 96, 2, 8, 9),
        r("VIS", 11, 96, 2, 8, 9),
        r("COL", 27, 108, 3, 4, 1),
        r("VIS", 27, 108, 3, 4, 15),
        # Chunk (1,4): Galería de los Péndulos (foso de pinchos + galería superior derecha)
        r("COL", 48, 112, 20, 1, 0),
        r("VIS", 48, 112, 20, 1, 0),
        r("META", 48, 112, 20, 2, 4),
        r("VIS", 48, 113, 20, 1, 11),
        r("COL", 67, 104, 12, 1, 1),
        r("VIS", 67, 104, 12, 1, 5),
        r("VIS", 75, 105, 2, 7, 9),
        # Chunk (2,4): Foso de la Campana Mayor
        r("COL", 86, 112, 10, 1, 0),
        r("VIS", 86, 112, 10, 1, 0),
        r("META", 86, 112, 10, 2, 4),
        r("VIS", 86, 113, 10, 1, 11),
        r("COL", 104, 112, 10, 1, 0),
        r("VIS", 104, 112, 10, 1, 0),
        r("META", 104, 112, 10, 2, 4),
        r("VIS", 104, 113, 10, 1, 11),
        r("COL", 88, 107, 6, 1, 3),
        r("VIS", 88, 107, 6, 1, 5),
        r("COL", 106, 107, 6, 1, 3),
        r("VIS", 106, 107, 6, 1, 5),
        r("VIS", 97, 98, 2, 14, 9),
        r("VIS", 101, 98, 2, 14, 9),
        # Chunk (3,4): Cámara del Sello Temporal (muro tx=158 + pasarela del coro)
        r("COL", 158, 95, 1, 14, 1),
        r("VIS", 158, 95, 1, 14, 15),
        r("COL", 124, 105, 14, 1, 3),
        r("VIS", 124, 105, 14, 1, 5),
        r("VIS", 130, 106, 2, 6, 9),
        # Chunk (4,4): Nave Central del Campanario
        r("COL", 166, 105, 10, 1, 3),
        r("VIS", 166, 105, 10, 1, 5),
        r("VIS", 170, 106, 2, 6, 9),
        r("COL", 182, 103, 10, 1, 3),
        r("VIS", 182, 103, 10, 1, 5),
        # Chunk (5,4): Galería de las Sombras (fosos flanqueando pilar central + puentes)
        r("COL", 206, 112, 9, 1, 0),
        r("VIS", 206, 112, 9, 1, 0),
        r("META", 206, 112, 9, 2, 4),
        r("VIS", 206, 113, 9, 1, 11),
        r("COL", 225, 112, 9, 1, 0),
        r("VIS", 225, 112, 9, 1, 0),
        r("META", 225, 112, 9, 2, 4),
        r("VIS", 225, 113, 9, 1, 11),
        r("COL", 208, 107, 5, 1, 3),
        r("VIS", 208, 107, 5, 1, 5),
        r("COL", 227, 107, 5, 1, 3),
        r("VIS", 227, 107, 5, 1, 5),
        r("COL", 219, 97, 1, 12, 1),
        r("VIS", 219, 97, 2, 15, 9),
        # Chunk (6,4): Base del Ascensor Este + galería superior
        r("COL", 245, 105, 13, 1, 1),
        r("VIS", 245, 105, 13, 1, 5),
        r("VIS", 250, 106, 2, 6, 9),
        # Chunk (7,4): Cripta del Pozo Este (rampa inclinada para sub-boss Pepe, libre el eje tx=285)
        r("COL", 294, 100, 10, 1, 3),
        r("VIS", 294, 100, 10, 1, 5),
        r("VIS", 298, 101, 2, 11, 9),
        r("COL", 306, 98, 9, 1, 3),
        r("VIS", 306, 98, 9, 1, 5),
        r("COL", 290, 107, 4, 5, 3),
        r("VIS", 290, 107, 4, 5, 5),
        r("COL", 294, 108, 4, 4, 3),
        r("VIS", 294, 108, 4, 4, 5),
        r("COL", 298, 109, 4, 3, 3),
        r("VIS", 298, 109, 4, 3, 5),
        r("COL", 302, 110, 4, 2, 3),
        r("VIS", 302, 110, 4, 2, 5),
        r("COL", 306, 111, 4, 1, 3),
        r("VIS", 306, 111, 4, 1, 5),
    ]

    # --- Entidades ---
    entities += [
        "# Zona 1 (El Pozo)",
        ent("spawn", "player_spawn", 32, 152),
        ent("npc_vigia", "npc", 64, 152),
        ent("switch_start", "switch", 96, 152),
        ent("egg_pozo_secreto", "collectible", 56, 40),
        ent("lore_techo", "lore", 96, 40),
        ent("door_start", "door", 200, 136),
        ent("owd_wyrm_pozo", "one_way_door", 408, 136),
        ent("ck_ledge", "checkpoint", 536, 56),
        ent("flood", "flood_switch", 776, 56),
        ent("bat_pozo_1", "bat", 880, 36),
        ent("ck_exit", "checkpoint", 1152, 56),
        ent("switch_well", "switch", 1112, 136),
        ent("door_well_hi", "door", 1128, 112),
        ent("door_well_lo", "door", 1128, 136),
        ent("egg_well", "collectible", 1440, 56),
        ent("bat_pozo_2", "bat", 1500, 124),
        ent("ck_mover", "checkpoint", 1620, 56),
        ent("plat_h", "mover", 1648, 64, "w: 3, h: 1, to_x: 1760, to_y: 64, speed: 48, pause: 0.6, tile: 6"),
        ent("lift_v", "mover", 1808, 64, "w: 3, h: 1, to_x: 1808, to_y: 136, speed: 40, pause: 0.8, tile: 6"),
        ent("ck_grav", "checkpoint", 1964, 152),
        ent("flip_up", "gravity_flip", 1984, 152),
        ent("plat_inv", "mover", 2048, 16, "w: 3, h: 1, to_x: 2120, to_y: 16, speed: 40, pause: 0.6, tile: 6"),
        ent("flip_down", "gravity_flip", 2176, 28),
        ent("ck_boss", "checkpoint", 2264, 152),
        ent("boss_pozo", "boss", 2400, 160),
        ent("door_boss1", "door", 2480, 136),
        "",
        "  # Zona 2 (Las Catacumbas)",
        ent("ck_cat_drop", "checkpoint", 2456, 336),
        ent("npc_cronista", "npc", 2424, 336),
        ent("egg_cat_1", "collectible", 2384, 272),
        ent("ck_hub2", "checkpoint", 2192, 336),
        ent("bat_cat_1", "bat", 2080, 248),
        ent("sw_elev_cat", "switch", 1964, 336),
        ent("elev_cat_pozo", "elevator", 1928, 160, "w: 3, h: 1, to_x: 1928, to_y: 328, speed: 56, pause: 0.5, tile: 6"),
        ent("door_hub2", "door", 1920, 256),
        ent("ck_pit2", "checkpoint", 2176, 520),
        ent("ck_altar2", "checkpoint", 2272, 520),
        ent("rel_double_jump", "ability_double_jump", 2480, 520),
        # Atajo fantasma sobre el foso de pinchos de la Cisterna del Altar (7,2): dos bloques
        # espectrales de 3x1 tiles que forman un puente cuando el Farol Revelador los desvela.
        ent("rb_cat_bridge_a", "reveal_block", 2352, 520),
        ent("rb_cat_bridge_b", "reveal_block", 2376, 520),
        ent("imp_cat_1", "imp", 1992, 464),
        ent("ck_east_low2", "checkpoint", 1888, 456),
        ent("plat_crypt2", "mover", 1832, 464, "w: 4, h: 1, to_x: 1664, to_y: 464, speed: 48, pause: 0.6, tile: 6"),
        ent("bat_cat_2", "bat", 1760, 416),
        ent("sw_sanctum2", "switch", 1472, 520),
        ent("lore_santuario2", "lore", 1436, 520),
        ent("egg_cat_2", "collectible", 1400, 456),
        ent("rel_dash", "ability_dash", 1352, 456),
        ent("owd_wyrm_cat_l", "one_way_door", 1280, 504),
        ent("ck_grav2", "checkpoint", 1848, 336),
        ent("flip_up2", "gravity_flip", 1816, 336),
        ent("flip_down2", "gravity_flip", 1656, 212),
        ent("wall_guardian", "break_wall", 1600, 320),
        ent("ck_boss2", "checkpoint", 1560, 336),
        ent("boss_catacomb", "boss", 1440, 344),
        ent("door_boss2", "door", 1280, 320),
        "",
        "  # Zona 3 (La Guarida del Wyrm)",
        ent("npc_centinela", "npc", 1244, 336),
        ent("wall_entry3", "break_wall", 1184, 320),
        ent("bat_wyrm_1", "bat", 1144, 248),
        ent("ck_abismo3", "checkpoint", 1096, 336),
        ent("egg_wyrm_1", "collectible", 1056, 272),
        ent("plat_wyrm", "mover", 872, 344, "w: 3, h: 1, to_x: 784, to_y: 344, speed: 44, pause: 0.5, tile: 6"),
        ent("bat_wyrm_2", "bat", 832, 248),
        ent("door_wyrm_seal", "door", 640, 256),
        ent("imp_wyrm_1", "imp", 1184, 528),
        ent("ck_invertido3", "checkpoint", 928, 520),
        ent("flip_up3", "gravity_flip", 904, 520),
        ent("flip_down3", "gravity_flip", 752, 396),
        ent("wall_secret3", "break_wall", 640, 504),
        ent("ck_santuario3", "checkpoint", 616, 520),
        ent("imp_santuario", "imp", 536, 528),
        ent("sw_seal3", "switch", 504, 520),
        ent("lore_wyrm", "lore", 464, 520),
        ent("egg_wyrm_2", "collectible", 384, 456),
        ent("rel_wall_climb", "ability_wall_climb", 24, 520),
        ent("lore_abismo", "lore", 48, 520),
        ent("ck_atajo3", "checkpoint", 560, 336),
        ent("elev_wyrm_pozo", "elevator", 480, 328, "w: 3, h: 1, to_x: 480, to_y: 160, speed: 56, pause: 0.5, tile: 6"),
        ent("lore_wyrm_seal", "lore", 400, 336),
        ent("door_seal_pozo", "door", 368, 320),
        ent("door_seal_cat", "door", 344, 320),
        ent("door_seal_archivo", "door", 320, 320),
        ent("ck_wyrm_arena", "checkpoint", 300, 336),
        ent("wyrm", "boss_dragon", 176, 344),
        ent("door_wyrm_exit", "door", 56, 320),
        ent("goal", "goal", 32, 336),
        "",
        "  # Zona 4 (Archivo Sumergido) y Zona 5 (Campanario Hundido)",
        ent("aq_ck_entrada", "checkpoint", 48, 704),
        ent("crust_archivo_0", "crustacean", 88, 640),
        ent("owd_archivo_oeste_l", "one_way_door", 312, 688),
        ent("elev_archivo", "elevator", 576, 528, "w: 3, h: 1, to_x: 576, to_y: 704, speed: 56, pause: 0.5, tile: 6"),
        ent("sw_elev_archivo", "switch", 616, 704),
        ent("crust_archivo_1", "crustacean", 680, 712),
        ent("aq_lore_archivo", "lore", 760, 704),
        ent("cr_archivo", "crystal", 800, 688),
        ent("egg_archivo", "collectible", 840, 704),
        ent("crust_archivo_2", "crustacean", 996, 712),
        ent("plat_archivo", "mover", 1048, 696, "w: 4, h: 1, to_x: 1144, to_y: 696, speed: 46, pause: 0.5, tile: 6"),
        ent("bat_archivo_1", "bat", 1116, 624),
        ent("aq_lore_presa", "lore", 1344, 704),
        ent("rb_presa", "reveal_block", 1428, 704),
        ent("crust_archivo_3", "crustacean", 1536, 712),
        ent("aq_ck_presa", "checkpoint", 1728, 704),
        ent("lore_sentinel", "lore", 1768, 704),
        ent("boss_sentinel", "boss_sentinel", 1864, 712),
        ent("door_sentinel", "door", 1984, 688),
        ent("aq_ck_profundo", "checkpoint", 2040, 704),
        ent("lore_sello_agua", "lore", 2088, 704),
        ent("elev_torre", "elevator", 2200, 712, "w: 3, h: 1, to_x: 2200, to_y: 888, speed: 56, pause: 0.5, tile: 6"),
        # Tapa fantasmal del pozo D2 (7,3 -> 7,4): al revelarla se puede cruzar el Archivo
        # sin caer al Campanario (atajo de backtracking opcional).
        ent("rb_aq_lid", "reveal_block", 2272, 712),
        ent("ck_archivo_este", "checkpoint", 2400, 704),
        # Campanario Hundido (cy=4)
        ent("rel_reveal", "ability_reveal", 76, 824),
        ent("lore_altar_oeste", "lore", 168, 888),
        ent("rb_west_a", "reveal_block", 184, 824),
        ent("rb_west_b", "reveal_block", 216, 784),
        ent("ck_santuario_rev", "checkpoint", 264, 888),
        ent("plat_campana", "mover", 472, 856, "w: 4, h: 1, to_x: 536, to_y: 856, speed: 44, pause: 0.5, tile: 6"),
        ent("crust_torre_1", "crustacean", 584, 832),
        ent("ck_campanario_o", "checkpoint", 592, 888),
        ent("bat_torre_0", "bat", 728, 824),
        ent("tw_lore_campana", "lore", 800, 888),
        ent("bat_torre_1", "bat", 1024, 808),
        ent("sw_torre_exit", "switch", 1120, 888),
        ent("egg_torre", "collectible", 1160, 888),
        ent("cr_torre", "crystal", 1224, 880),
        ent("door_timed_torre", "door", 1264, 872),
        ent("sw_timed_torre", "timed_switch", 1320, 888),
        ent("tw_ck", "checkpoint", 1376, 888),
        ent("imp_torre_1", "imp", 1520, 896),
        ent("bat_torre_2", "bat", 1684, 820),
        ent("crust_torre_2", "crustacean", 2016, 840),
        ent("sw_elev_torre", "switch", 2160, 888),
    ]

    links += [
        "  - {from: switch_start,    to: door_start}",
        "  - {from: switch_well,     to: door_well_hi}",
        "  - {from: switch_well,     to: door_well_lo}",
        "  - {from: boss_pozo,       to: door_boss1}",
        "  - {from: boss_pozo,       to: door_seal_pozo}",
        "  - {from: sw_elev_cat,     to: elev_cat_pozo}",
        "  - {from: sw_sanctum2,     to: door_hub2}",
        "  - {from: boss_catacomb,   to: door_boss2}",
        "  - {from: boss_catacomb,   to: door_seal_cat}",
        "  - {from: sw_seal3,        to: door_wyrm_seal}",
        "  - {from: wyrm,            to: door_wyrm_exit}",
        "  - {from: boss_sentinel,   to: door_sentinel}",
        "  - {from: boss_sentinel,   to: door_seal_archivo}",
        "  - {from: sw_elev_archivo, to: elev_archivo}",
        "  - {from: sw_elev_torre,   to: elev_torre}",
        "  - {from: sw_timed_torre,  to: door_timed_torre}",
        "  - {from: sw_torre_exit,   to: door_timed_torre}",
    ]

    ropes += [
        "  - {x: 392,  y: 24,  segments: 16, seg_len: 6}",
        "  - {x: 1352, y: 24,  segments: 16, seg_len: 6}",
        "  - {x: 2372, y: 400, segments: 15, seg_len: 6}",
        "  - {x: 704,  y: 208, segments: 11, seg_len: 6}",
        "  - {x: 1112, y: 568, segments: 16, seg_len: 6}",
        "  - {x: 728,  y: 768, segments: 14, seg_len: 6}",
        "  - {x: 432,  y: 768, segments: 15, seg_len: 6}",
    ]

    water += [
        "  - {x: 232,  y: 136, w: 64,  h: 24, stiffness: 0.02, damping: 0.04}",
        "  - {x: 808,  y: 136, w: 320, h: 24, stiffness: 0.02, damping: 0.04}",
        "  - {x: 2472, y: 320, w: 48,  h: 24, stiffness: 0.02, damping: 0.04}",
        "  - {x: 2072, y: 504, w: 80,  h: 24, stiffness: 0.02, damping: 0.04}",
        "  - {x: 984,  y: 504, w: 48,  h: 24, stiffness: 0.02, damping: 0.04}",
        "  - {x: 664,  y: 504, w: 64,  h: 24, stiffness: 0.02, damping: 0.04}",
        "  - {x: 80,   y: 688, w: 64,  h: 24, stiffness: 0.02, damping: 0.04}",
        "  - {x: 416,  y: 688, w: 72,  h: 24, stiffness: 0.02, damping: 0.04}",
        "  - {x: 1632, y: 688, w: 48,  h: 24, stiffness: 0.02, damping: 0.04}",
    ]

    bd_grid = [
        # cy = 0
        (0, 0, "pozo", 0),
        (1, 0, "raices", 7),
        (2, 0, "grieta", 14),
        (3, 0, "cisterna", 21),
        (4, 0, "nido", 28),
        (5, 0, "engranajes", 35),
        (6, 0, "invertido", 42),
        (7, 0, "arena", 49),
        # cy = 1
        (0, 1, "arena", 204),
        (1, 1, "raices", 203),
        (2, 1, "abismo", 202),
        (3, 1, "grieta", 201),
        (4, 1, "guarida", 104),
        (5, 1, "invertido", 103),
        (6, 1, "abismo", 102),
        (7, 1, "cripta", 101),
        # cy = 2
        (0, 2, "nido", 208),
        (1, 2, "santuario", 207),
        (2, 2, "invertido", 206),
        (3, 2, "cueva", 205),
        (4, 2, "santuario", 108),
        (5, 2, "engranajes", 107),
        (6, 2, "pozo", 106),
        (7, 2, "cisterna", 105),
        # cy = 3 (Archivo Sumergido / Aqueduct)
        (0, 3, "aqueduct", 300),
        (1, 3, "aqueduct", 301),
        (2, 3, "aqueduct", 302),
        (3, 3, "aqueduct", 303),
        (4, 3, "aqueduct", 304),
        (5, 3, "aqueduct", 305),
        (6, 3, "aqueduct", 306),
        (7, 3, "aqueduct", 307),
        # cy = 4 (Torre de los Ecos / Tower)
        (0, 4, "tower", 400),
        (1, 4, "tower", 401),
        (2, 4, "tower", 402),
        (3, 4, "tower", 403),
        (4, 4, "tower", 404),
        (5, 4, "tower", 405),
        (6, 4, "tower", 406),
        (7, 4, "cripta", 747),
    ]
    for cx, cy, theme, seed in bd_grid:
        backdrops.append(f"  - {{cx: {cx}, cy: {cy}, theme: {theme}, seed: {seed}}}")

    dialogs += [
        '  - {entity: npc_vigia,        trigger: interact, speaker: "VIGIA DEL UMBRAL",            text: "LA ORDEN ENCERRO AL WYRM/BAJO TRES SELLOS ANTIGUOS.|SIN FUEGO DE DRAGON ARRIBA,/EL MUNDO SE HIELA EN SOMBRA.|LLEVA TU LLAMA A LO PROFUNDO:/ROMPE LOS SELLOS Y SALVALOS."}',
        '  - {entity: egg_pozo_secreto, trigger: pickup,   speaker: "NIDADA DE LA CUMBRE",         text: "ESCONDIDA EN LO ALTO DEL POZO/SU CASCARA GUARDA ECOS TIBIOS.|TU LLAMA DESPIERTA AL DRAGON/QUE LA ORDEN QUISO APAGAR."}',
        '  - {entity: lore_techo,       trigger: interact, speaker: "ESTELA DE LA BOVEDA",         text: "OCHO NIDADAS DISPERSO LA ORDEN/DESDE EL POZO AL CAMPANARIO.|REUNELAS TODAS EN EL NIDO/PARA QUE RENAZCA LA ESTIRPE."}',
        '  - {entity: egg_well,         trigger: pickup,   speaker: "NIDADA DE BRONCE",            text: "EL HUEVO DEL POZO RESPIRA:/UNA BRASA ANTIGUA DESPIERTA|Y RECONOCE TU LLAMA VIVA./NO SON PIEDRAS: SON DRAGONES."}',
        '  - {entity: npc_cronista,     trigger: interact, speaker: "CRONISTA DE LA CRIPTA",       text: "HAS ROTO EL SELLO DE PIEDRA,/MAS QUEDAN SOMBRA Y AGUA.|BAJA AL FOSO POR LAS RELIQUIAS/ANTES DE RETAR AL GUARDIAN."}',
        '  - {entity: egg_cat_1,        trigger: pickup,   speaker: "NIDADA DE LA CRIPTA",         text: "ARRANCADA DEL NIDO DEL WYRM,/FUE SELLADA ENTRE CENIZAS.|TU CALOR DEVUELVE EL PULSO/AL FUTURO DE LOS ALADOS."}',
        '  - {entity: rel_double_jump,  trigger: pickup,   speaker: "RELIQUIA: ALAS DE DRAGON",    text: "ALAS DE CRIA ENVUELVEN TU SER/Y TE ELEVAN EN EL AIRE.|PULSA SALTO EN PLENO VUELO/PARA ALCANZAR REPISAS ALTAS."}',
        '  - {entity: lore_santuario2,  trigger: interact, speaker: "ESTELA DEL SANTUARIO",        text: "TRES COLOSOS FORJO LA VIGIA:/PIEDRA, SOMBRA Y AGUA FRIA.|ACTIVA LA PALANCA DEL ALTAR/PARA ABRIR EL PASO SUPERIOR."}',
        '  - {entity: egg_cat_2,        trigger: pickup,   speaker: "NIDADA DE BRASA",             text: "SU CASCARA ARDE SIN QUEMAR:/LATEN ALAS BAJO LA ROCA.|LA ORDEN TEMIA QUE SU FUEGO/FUNDIESE LOS TRES SELLOS."}',
        '  - {entity: rel_dash,         trigger: pickup,   speaker: "RELIQUIA: GARRA DE BRASA",    text: "EL IMPETU DRACONICO ARDE/EN CADA EMBESTIDA TUYA!|PULSA E, X O K PARA EMBESTIR/Y QUEBRAR MUROS AGRIETADOS."}',
        '  - {entity: npc_centinela,    trigger: interact, speaker: "CENTINELA DISIDENTE",         text: "AL OESTE AGUARDA EL PORTICO/QUE ENCIERRA AL VIEJO WYRM.|AUN FALTA EL SELLO DEL AGUA:/BAJA AL SANTUARIO Y AL ARCHIVO|PARA LIBERAR A LA SIERPE/DE SU LARGO TORMENTO."}',
        '  - {entity: egg_wyrm_1,       trigger: pickup,   speaker: "NIDADA DEL UMBRAL",           text: "TAN CERCA DEL WYRM CAUTIVO,/ESTA CRIA OIA SU LAMENTO.|AL SENTIR TU LLAMA CERCANA,/SU ESCAMA VUELVE A BRILLAR."}',
        '  - {entity: lore_wyrm,        trigger: interact, speaker: "CRONICA DEL WYRM",            text: "SIGLOS DE CADENAS NUBLARON/LA MENTE DEL NOBLE WYRM.|CUATRO GOLPES EN SU CORONA/ROMPERAN SU YUGO DE DOLOR.|USA DASH ENTRE SUS BRASAS/Y BAJA AL POZO DEL ARCHIVO."}',
        '  - {entity: egg_wyrm_2,       trigger: pickup,   speaker: "NIDADA DEL SANTUARIO",        text: "OTRAS DOS NIDADAS YACEN ABAJO/EN EL ARCHIVO Y EL CAMPANARIO.|BAJA A LAS AGUAS PROFUNDAS/PARA REUNIR A TODA LA PROLE."}',
        '  - {entity: rel_wall_climb,   trigger: pickup,   speaker: "RELIQUIA: GARRAS DEL POZO",   text: "GARRAS DE PIEDRA DRACONICA!/DESLIZATE Y SALTA ENTRE MUROS.|ESCALA LAS CHIMENEAS PROFUNDAS/Y LA BOVEDA ALTA DEL INICIO!"}',
        '  - {entity: lore_abismo,      trigger: interact, speaker: "ESTELA DEL PUENTE ANTIGUO",   text: "ANTES DE LA ORDEN, LOS ALADOS/CRUZABAN LIBRES ESTE ABISMO.|ROMPE LOS TRES SELLOS DE ABAJO/Y LIBERA AL WYRM EN EL NIDO."}',
        '  - {entity: lore_wyrm_seal,   trigger: interact, speaker: "PORTICO DE LOS TRES SELLOS",  text: "TRES SELLOS GUARDAN AL WYRM:/PIEDRA, SOMBRA Y AGUA PROFUNDA|ROMPE EL SELLO DEL ARCHIVO/DESCENDIENDO POR EL SANTUARIO.|SOLO ENTONCES SE ABRIRA/EL CAMINO AL NIDO PRIMORDIAL."}',
        '  - {entity: aq_lore_archivo,  trigger: interact, speaker: "ESTELA DEL ARCHIVO",          text: "LA ORDEN INUNDO ESTAS BOVEDAS/PARA AHOGAR EL TERCER SELLO.|QUIEBRA EL CRISTAL CON DASH/Y AVANZA HACIA LA GRAN PRESA."}',
        '  - {entity: egg_archivo,      trigger: pickup,   speaker: "NIDADA DEL ARCHIVO",          text: "NI EL AGUA HELADA APAGO/LA BRASA DENTRO DEL CRISTAL.|SU LATIDO RESPONDE AL TUYO:/LA ESTIRPE RECUERDA EL SOL."}',
        '  - {entity: aq_lore_presa,    trigger: interact, speaker: "ESTELA DE LA PRESA",          text: "LA PRESA GUARDA EL PASO/HACIA EL CENTINELA DEL AGUA.|MAS ALLA, EL POZO DEL ESTE/BAJA AL CAMPANARIO HUNDIDO."}',
        '  - {entity: lore_sentinel,    trigger: interact, speaker: "ESTELA DEL CENTINELA",        text: "ESTE COLOSO ACUATICO CUSTODIA/EL TERCER SELLO DE LA ORDEN.|TRES GOLPES SOBRE SU CORONA/QUEBRARAN EL SELLO DEL AGUA."}',
        '  - {entity: lore_sello_agua,  trigger: interact, speaker: "ALTAR DEL SELLO ROTO",        text: "EL SELLO DEL AGUA HA CAIDO!/EL PORTICO ARRIBA SE ABRE.|BAJA AL ESTE POR LA RELIQUIA/O SUBE A LIBERAR AL WYRM!"}',
        '  - {entity: tw_lore_campana,  trigger: interact, speaker: "CAMPANA DEL LETARGO",         text: "CON SU ECO LA ORDEN ADORMECIO/A LAS NIDADAS DEL SUBSUELO.|AL OESTE REPOSA LA LLAMA/QUE REVELA SUS PASOS OCULTOS."}',
        '  - {entity: egg_torre,        trigger: pickup,   speaker: "NIDADA DEL CAMPANARIO",       text: "DORMIDA POR LA GRAN CAMPANA,/DESPIERTA AL CESAR EL REPIQUE.|TU LLAMA DISIPA EL LETARGO/IMPUESTO POR LA VIEJA ORDEN."}',
        '  - {entity: lore_altar_oeste, trigger: interact, speaker: "ALTAR DE LA VIGIA",           text: "AQUI OCULTO LA ORDEN LA LUZ/QUE DESVELA SU ARQUITECTURA.|TOMA LA RELIQUIA Y MIRA ATRAS:/ESCALONES TE ALZAN AL ARCHIVO!"}',
        '  - {entity: rel_reveal,       trigger: pickup,   speaker: "RELIQUIA: LLAMA REVELADORA",  text: "TU LLAMA AHORA DESVELA/LA PIEDRA ESPECTRAL OCULTA!|ACERCATE A LOS BLOQUES TENUES/PARA HACERLOS ROCA SOLIDA."}',
    ]
    dialogs = [d.rstrip() for d in dialogs]

    add_backtracking(rects, entities, links, dialogs)

    guides += [
        "  - {kind: shaft, x: 2504, up_x: 1940, split_y: 184, y_top: 152, y_bot: 320}",
        "  - {kind: shaft, x: 2112, up_x: 2096, split_y: 368, y_top: 336, y_bot: 464}",
        "  - {kind: shaft, x: 1008, up_x: 1044, split_y: 368, y_top: 336, y_bot: 464}",
        "  - {kind: shaft, x: 696,  up_x: 696,  split_y: 368, y_top: 336, y_bot: 464}",
        "  - {kind: shaft, x: 428,  up_x: 588,  split_y: 552, y_top: 520, y_bot: 704}",
        "  - {kind: shaft, x: 2284, up_x: 2212, split_y: 736, y_top: 704, y_bot: 888}",
        "  - {kind: shaft, x: 2284, up_x: 208,  split_y: 736, y_top: 704, y_bot: 888}",
        "  - {target: switch_start,    gate: door_start,     forward_x: 216}",
        "  - {target: flood,           forward_x: 1130}",
        "  - {target: boss_pozo,       gate: door_boss1,     forward_x: 2496}",
        "  - {target: rel_double_jump, style: ability,       below_y: 184}",
        "  - {target: sw_sanctum2,     gate: door_hub2,      below_y: 184}",
        "  - {target: rel_dash,        style: ability,       below_y: 184}",
        "  - {target: boss_catacomb,   gate: door_boss2,     below_y: 184}",
        "  - {target: sw_seal3,        gate: door_wyrm_seal, below_y: 184}",
        "  - {target: rel_wall_climb,  style: ability,       below_y: 184}",
        "  - {target: boss_sentinel,   gate: door_sentinel,  below_y: 184}",
        "  - {target: rel_reveal,      style: ability,       below_y: 552}",
        "  - {target: wyrm,            gate: door_wyrm_exit, below_y: 184}",
    ]

    lines = [
        "# world.yaml — Mundo Metroidvania unificado (8x5 chunks = 320x115 tiles = 2560x920 px).",
        "# Generado automáticamente por tools/gen_world.py — NO editar a mano.",
        "name: world",
        "size_chunks: [8, 5]",
        "",
        "fill:",
        "  VIS: 0",
        "",
        "rects:",
        *rects,
        "",
        "entities:",
        *entities,
        "",
        "links:",
        *links,
        "",
        "ropes:",
        *ropes,
        "",
        "water:",
        *water,
        "",
        "backdrops:",
        *backdrops,
        "",
        "dialogs:",
        *dialogs,
        "",
        "guide:",
        *guides,
        "",
    ]
    return "\n".join(lines)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-o", "--output", type=Path, help="escribe el archivo YAML generado")
    ap.add_argument("--check", type=Path, help="falla si el archivo difiere del generador")
    args = ap.parse_args()
    if not (args.output or args.check):
        ap.print_help()
        return 2

    generated = build_world_yaml()
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(generated, encoding="utf-8", newline="\n")
        print(f"gen_world: {args.output} (8x5 chunks, {len(generated)} bytes)")

    if args.check:
        if not args.check.is_file():
            print(f"FAIL {args.check} no existe", file=sys.stderr)
            return 1
        actual = args.check.read_text(encoding="utf-8").replace("\r\n", "\n")
        if actual != generated:
            print(f"FAIL {args.check} difiere de tools/gen_world.py", file=sys.stderr)
            return 1
        print(f"gen_world: {args.check} OK")

    return 0


if __name__ == "__main__":
    sys.exit(main())
