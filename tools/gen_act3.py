#!/usr/bin/env python3
"""Genera assets/maps/src/act3.yaml — Acto III: La Superficie (mundo abierto 20x5 = 100 zonas).

Doble de extensión que el Acto II (50 cuartos -> 100 zonas abiertas, 6400x920 px):
- Cielo abierto sin techos de catacumba, backdrop `superficie` con parallax multicapa y
  antiguos castillos rotos por dragones.
- Árboles gigantes trepables (troncos verticales + ramas one-way en 5 niveles de altura)
  para escalar y cruzar por las copas a otras regiones.
- 1 monstruo tipo Pepe (`pepe_ling`) en cada una de las 100 zonas (20x5).
- Fauna ambiental no hostil pasando por detrás del héroe (`wildlife_panther`, `wildlife_elephant`).
- Trampas avanzadas (pinchos, plataformas móviles, bloques espectrales, muros rompibles).
- Sub-bosses Pepe (3 estocadas -> desbloquean el arma del héroe) y Jefe Final Dragón (6 estocadas).
- 5 Easter Eggs secretos con lore y huevos ocultos.

Uso:
  python3 tools/gen_act3.py -o assets/maps/src/act3.yaml
  python3 tools/gen_act3.py --check assets/maps/src/act3.yaml
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

MAP_W_CHUNKS = 20
MAP_H_CHUNKS = 5
CHUNK_W = 40
CHUNK_H = 23
TILE = 8
W_TILES = MAP_W_CHUNKS * CHUNK_W  # 800
H_TILES = MAP_H_CHUNKS * CHUNK_H  # 115


def r(layer: str, x: int, y: int, w: int, h: int, tile: int) -> str:
    return f"  - {{layer: {layer}, x: {x}, y: {y}, w: {w}, h: {h}, tile: {tile}}}"


def ent(name: str, etype: str, x: int, y: int, extra: str = "") -> str:
    tail = f", {extra}" if extra else ""
    return f"  - {{name: {name}, type: {etype}, x: {x}, y: {y}{tail}}}"


def build_yaml() -> str:
    rects: list[str] = [
        "  # Fronteras exteriores abiertas (sin techo: cielo abierto de superficie)",
        r("COL", 0, 0, 1, H_TILES, 1),
        r("VIS", 0, 0, 1, H_TILES, 17),
        r("COL", W_TILES - 1, 0, 1, H_TILES, 1),
        r("VIS", W_TILES - 1, 0, 1, H_TILES, 17),
        "  # Pradera / suelo base continuo de la superficie (cy=4, ty=111..114)",
        r("COL", 1, 111, W_TILES - 2, 4, 1),
        r("VIS", 1, 111, W_TILES - 2, 4, 17),
    ]

    # Ramas / plataformas en cada fila de altura (cy=0..3) y árboles trepables entre columnas.
    # Altura de plataforma por fila de chunk (en tiles, dentro de los 23 tiles del chunk):
    row_plat_ty = {
        0: 18,   # copas altas / torres de ruinas
        1: 41,   # copas medias / puentes colgantes
        2: 64,   # ramas bajas / murallas rotas
        3: 87,   # laderas y terrazas del bosque
        4: 111,  # suelo principal de la superficie
    }

    for cx in range(MAP_W_CHUNKS):
        x0 = cx * CHUNK_W
        # Árboles gigantes trepables en columnas 1..18 (paso libre abajo en ty=106..110)
        if 1 <= cx <= 18:
            trunk_x = x0 + (18 if (cx % 2 == 0) else 22)
            # Tronco sólido trepable desde las ramas bajas hasta las copas (y=20..104)
            rects.append(f"  # Árbol gigante trepable zona cx={cx}")
            rects.append(r("COL", trunk_x, 20, 2, 85, 1))
            rects.append(r("VIS", trunk_x, 20, 2, 85, 9))
            # Ramas escalonadas one-way a ambos lados del tronco para trepar y cruzar
            for cy in range(4):
                py = row_plat_ty[cy]
                bx = max(2, x0 + 4)
                bw = 32 if cx < 19 else 28
                rects.append(r("COL", bx, py, bw, 1, 3))
                rects.append(r("VIS", bx, py, bw, 1, 5))
                # Escalón intermedio de copa para permitir ascenso fluido con el nuevo salto contenido
                mid_y = py + 11
                sx = max(2, trunk_x - 10) if (cy % 2 == 0) else min(W_TILES - 10, trunk_x + 3)
                rects.append(r("COL", sx, mid_y, 8, 1, 3))
                rects.append(r("VIS", sx, mid_y, 8, 1, 5))
        else:
            # Columnas extremas (cx=0 inicio y cx=19 arena final): terrazas abiertas
            for cy in range(4):
                py = row_plat_ty[cy]
                bx = x0 + 6
                bw = 26
                rects.append(r("COL", bx, py, bw, 1, 3))
                rects.append(r("VIS", bx, py, bw, 1, 5))

        # Trampas de pinchos en la superficie (fosos escalonados en claros cx=2..17)
        if 2 <= cx <= 17 and (cx % 2 == 0):
            pit_x = x0 + 8
            pit_w = 5 if cx < 10 else 6
            rects.append(f"  # Foso de pinchos de superficie cx={cx}")
            rects.append(r("COL", pit_x, 111, pit_w, 1, 0))
            rects.append(r("VIS", pit_x, 111, pit_w, 1, 0))
            rects.append(r("META", pit_x, 111, pit_w, 2, 4))
            rects.append(r("VIS", pit_x, 112, pit_w, 1, 11))
            # Pequeño puente aéreo de apoyo sobre fosos anchos
            rects.append(r("COL", pit_x + 1, 106, 3, 1, 3))
            rects.append(r("VIS", pit_x + 1, 106, 3, 1, 5))

        # Trampas de pinchos en ramas altas (cy=1 y cy=2) en zonas impares
        if 3 <= cx <= 17 and (cx % 3 == 0):
            spy = row_plat_ty[2] - 1
            rects.append(r("META", x0 + 10, spy, 4, 1, 4))
            rects.append(r("VIS", x0 + 10, spy, 4, 1, 11))

    # Muro de cierre de la arena final (cx=19, cy=4) hasta derrotar al Dragón de la Superficie
    rects.append("  # Muro del santuario final (cx=19, cy=4)")
    rects.append(r("COL", 790, 92, 1, 15, 1))
    rects.append(r("VIS", 790, 92, 1, 15, 17))
    rects.append(r("META", 793, 109, 3, 2, 3))

    entities: list[str] = [
        "  # Claro inicial de la Superficie (cx=0, cy=4): spawn + reliquias de movilidad",
        ent("spawn", "player_spawn", 48, 880),
        ent("lore_act3_intro", "lore", 88, 880),
        ent("rel_a3_dj", "ability_double_jump", 120, 880),
        ent("rel_a3_dash", "ability_dash", 152, 880),
        ent("rel_a3_wc", "ability_wall_climb", 184, 880),
        ent("rel_a3_rev", "ability_reveal", 216, 880),
    ]

    # Checkpoints distribuidos a lo largo de la superficie abierta
    checkpoints = [
        ("ck_a3_bosque", 680, 880),
        ("ck_a3_copas", 1660, 320),
        ("ck_a3_ruinas", 3260, 880),
        ("ck_a3_torre", 4860, 504),
        ("ck_a3_arena", 6096, 880),
    ]
    for name, x, y in checkpoints:
        entities.append(ent(name, "checkpoint", x, y))

    # 100 monstruos tipo Pepe (pepe_ling): exactamente 1 en cada una de las 100 zonas (cx=0..19, cy=0..4)
    entities.append("  # 100 Pepe-lings: 1 monstruo parecido a Pepe en cada zona (20x5)")
    for cy in range(MAP_H_CHUNKS):
        py_px = row_plat_ty[cy] * TILE
        for cx in range(MAP_W_CHUNKS):
            # Evitar superponer el spawn exacto en (0,4) o el goal en (19,4)
            if cx == 0 and cy == 4:
                px = 264
            elif cx == 19 and cy == 4:
                px = 6144
            else:
                px = cx * CHUNK_W * TILE + 112 + ((cx * 17 + cy * 23) % 72)
            entities.append(ent(f"pepe_z_{cx}_{cy}", "pepe_ling", px, py_px))

    # Fauna ambiental no hostil en segundo plano: Panteras y Elefantes pasando por detrás
    entities.append("  # Fauna ambiental no hostil en plano trasero (Panteras y Elefantes)")
    for i, cx in enumerate([0, 2, 4, 6, 8, 10, 12, 14, 16, 18]):
        px = cx * CHUNK_W * TILE + 160
        entities.append(ent(f"panther_{i}", "wildlife_panther", px, 888))
    for i, cx in enumerate([1, 3, 5, 7, 9, 11, 13, 15, 17]):
        px = cx * CHUNK_W * TILE + 160
        entities.append(ent(f"elephant_{i}", "wildlife_elephant", px, 888))

    # Enemigos adicionales de variedad en copas y ruinas (murciélagos y escarabajos)
    entities.append("  # Enemigos aéreos y acorazados en copas y ruinas")
    for cx in [3, 6, 9, 12, 15, 18]:
        entities.append(ent(f"bat_a3_{cx}", "bat", cx * CHUNK_W * TILE + 160, 260))
    for cx in [4, 8, 12, 16]:
        entities.append(ent(f"crust_a3_{cx}", "crustacean", cx * CHUNK_W * TILE + 180, 696))

    # Plataformas móviles, bloques espectrales y muros rompibles (trampas y exploración)
    entities.append("  # Mecanismos de superficie: plataformas móviles, bloques espectrales y muros rompibles")
    entities.append(ent("mover_a3_1", "mover", 960, 328, "w: 4, h: 1, to_x: 1120, to_y: 328, speed: 46, pause: 0.4, tile: 6"))
    entities.append(ent("mover_a3_2", "mover", 2560, 512, "w: 4, h: 1, to_x: 2740, to_y: 512, speed: 52, pause: 0.4, tile: 6"))
    entities.append(ent("mover_a3_3", "mover", 4160, 328, "w: 4, h: 1, to_x: 4360, to_y: 328, speed: 56, pause: 0.4, tile: 6"))
    entities.append(ent("rb_a3_1", "reveal_block", 3920, 144))
    entities.append(ent("rb_a3_2", "reveal_block", 3960, 144))
    entities.append(ent("bw_a3_secret1", "break_wall", 2320, 864))
    entities.append(ent("bw_a3_secret2", "break_wall", 4920, 672))

    # 2 Sub-bosses Pepe (3 estocadas -> desbloquean el arma del héroe)
    entities.append("  # Sub-bosses Pepe (3 estocadas -> desbloquean el arma del héroe)")
    entities.append(ent("subboss_pepe_claro", "boss_pepe", 460, 888))
    entities.append(ent("subboss_pepe_ruinas", "boss_pepe", 3360, 512))

    # 5 Easter Eggs secretos (huevos dorados + estelas ocultas)
    entities.append("  # 5 Easter Eggs secretos en copas altas y ruinas")
    entities.append(ent("egg_ee_copas", "collectible", 1040, 136))
    entities.append(ent("lore_ee_copas", "lore", 1072, 136))
    entities.append(ent("egg_ee_dragon", "collectible", 2360, 880))
    entities.append(ent("lore_ee_dragon", "lore", 2392, 880))
    entities.append(ent("egg_ee_elefantes", "collectible", 3992, 136))
    entities.append(ent("lore_ee_elefantes", "lore", 4024, 136))
    entities.append(ent("egg_ee_pantera", "collectible", 4960, 688))
    entities.append(ent("lore_ee_pantera", "lore", 4992, 688))
    entities.append(ent("egg_ee_torre", "collectible", 5840, 136))
    entities.append(ent("lore_ee_torre", "lore", 5872, 136))

    # Jefe Final del Acto III (Dragón de la Superficie, 6 estocadas) -> puerta -> meta
    entities.append("  # Jefe Final del Acto III (6 estocadas) y meta")
    entities.append(ent("boss_act3_dragon", "boss_dragon", 6240, 888))
    entities.append(ent("door_act3_exit", "door", 6320, 864))
    entities.append(ent("goal", "goal", 6360, 880))

    links = [
        "  - {from: boss_act3_dragon, to: door_act3_exit}",
    ]

    backdrops = [
        f"  - {{cx: {cx}, cy: {cy}, theme: superficie, seed: {3001 + cy * MAP_W_CHUNKS + cx}}}"
        for cy in range(MAP_H_CHUNKS)
        for cx in range(MAP_W_CHUNKS)
    ]

    dialogs = [
        '  - {entity: lore_act3_intro,   trigger: interact, speaker: "LA SUPERFICIE",       text: "AL FIN EL CIELO ABIERTO!/TREPA LOS ARBOLES GIGANTES.|VENCE AL SUB-BOSS EN 3 GOLPES/PARA FORJAR TU ARMA."}',
        '  - {entity: lore_ee_copas,     trigger: interact, speaker: "SECRETO DE LAS COPAS", text: "DESDE AQUI SE VEN LOS CASTILLOS/QUE LOS DRAGONES QUEBRARON.|SOLO QUIEN TREPA HASTA EL CIELO/HALLA ESTE NIDO."}',
        '  - {entity: lore_ee_dragon,    trigger: interact, speaker: "CRONICA ROTA",        text: "ESTE MURO OCULTABA UNA ESCAMA/DEL PRIMER DRAGON DEL VALLE.|SEIS ESTOCADAS DOBLEGAN/A LOS SENORES DEL CIELO."}',
        '  - {entity: lore_ee_elefantes, trigger: interact, speaker: "MANADA ANCESTRAL",    text: "LOS ELEFANTES CAMINAN LIBRES/SIN TEMER A LAS SOMBRAS.|EL MUNDO VUELVE A RESPIRAR/BAJO EL SOL."}',
        '  - {entity: lore_ee_pantera,   trigger: interact, speaker: "SOMBRA SILENCIOSA",   text: "LA PANTERA NO ES ENEMIGA:/SOLO VIGILA EL BOSQUE VIEJO.|SIGUE LAS COPAS HASTA LA TORRE."}',
        '  - {entity: lore_ee_torre,     trigger: interact, speaker: "CORONA DE LA RUINA",  text: "EASTER EGG DEL VIGIA:/HAS DOMINADO CIELO Y RAICES.|ADELANTE ESPERA EL ULTIMO DRAGON."}',
    ]

    lines = [
        "# act3.yaml — Acto III: La Superficie (mundo abierto 20x5 = 100 zonas, 6400x920 px).",
        "# Generado automáticamente por tools/gen_act3.py — NO editar a mano.",
        "name: act3",
        f"size_chunks: [{MAP_W_CHUNKS}, {MAP_H_CHUNKS}]",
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
        "backdrops:",
        *backdrops,
        "",
        "dialogs:",
        *dialogs,
        "",
    ]
    return "\n".join(lines)


def main() -> int:
    ap = argparse.ArgumentParser(description="Generador determinista de act3.yaml (Acto III: 100 zonas abiertas).")
    ap.add_argument("-o", "--output", type=Path, help="archivo YAML de salida")
    ap.add_argument("--check", type=Path, help="falla si el archivo no coincide con el generador")
    args = ap.parse_args()
    content = build_yaml()
    if args.check:
        actual = args.check.read_text(encoding="utf-8")
        if actual != content:
            print(f"gen_act3: {args.check} no coincide con tools/gen_act3.py", file=sys.stderr)
            return 1
        print(f"gen_act3: {args.check} OK (100 zonas abiertas)")
        return 0
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(content, encoding="utf-8", newline="\n")
        print(f"gen_act3: {args.output} ({len(content)} bytes, 100 zonas abiertas)")
        return 0
    sys.stdout.write(content)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
