#!/usr/bin/env python3
"""Genera assets/maps/src/act3.yaml — Acto III: La Superficie (mundo abierto 20x5 = 100 zonas).

Doble de extensión que el Acto II (50 cuartos -> 100 zonas abiertas, 6400x920 px):
- Cielo abierto sin techos de catacumba, backdrop `superficie` con parallax multicapa y
  antiguos castillos rotos por dragones.
- Árboles gigantes realmente trepables: troncos pasables con corteza `META 5` (`kMetaClimb`)
  desde el suelo hasta las copas (trepables con ↑/↓) + ramas escalonadas cada 4-5 tiles
  (32-40 px) a ambos lados, dejando libre el canal del tronco para subir sin chocar.
- 1 monstruo tipo Pepe (`pepe_ling`) en cada una de las 100 zonas (20x5).
- Fauna ambiental no hostil en plano trasero cruzando de largo despacio (`wildlife_deer`,
  `wildlife_elephant`, `wildlife_bird`).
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


def trunk_x_for(cx: int) -> int | None:
    """Columna izquierda (en tiles globales) del tronco trepable del chunk cx."""
    x0 = cx * CHUNK_W
    if cx == 0:
        return x0 + 28
    if 1 <= cx <= 18:
        return x0 + (18 if (cx % 2 == 0) else 22)
    return None


def build_yaml() -> str:
    rects: list[str] = [
        "  # Fronteras exteriores abiertas (sin techo: cielo abierto de superficie)",
        r("COL", 0, 0, 1, H_TILES, 1),
        r("VIS", 0, 0, 1, H_TILES, 17),
        r("COL", W_TILES - 1, 0, 1, H_TILES, 1),
        r("VIS", W_TILES - 1, 0, 1, H_TILES, 17),
        "  # Pradera / suelo base continuo de la superficie (cy=4, ty=111..114)",
        r("COL", 1, 111, W_TILES - 2, 4, 1),
        r("VIS", 1, 111, W_TILES - 2, 1, 3),
        r("VIS", 1, 112, W_TILES - 2, 3, 17),
    ]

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
        trunk_x = trunk_x_for(cx)

        if trunk_x is not None:
            rects.append(f"  # Árbol gigante trepable zona cx={cx} (META 5 = kMetaClimb, canal libre)")
            # Tronco pasable (COL=0) con corteza oscura (VIS=13 -> darkwood) y trepable (META=5)
            # desde el suelo (ty=110) hasta 1 tile sobre la copa (ty=17) para salir fácil arriba.
            rects.append(r("VIS", trunk_x, 17, 2, 94, 13))
            rects.append(r("META", trunk_x, 17, 2, 94, 5))
            # Copa decorativa de follaje verde en la cima del árbol (pasable, VIS=3 -> grass)
            canopy_x = max(2, trunk_x - 4)
            canopy_w = min(10, W_TILES - 2 - canopy_x)
            rects.append(r("VIS", canopy_x, 14, canopy_w, 3, 3))

            # Ramas principales en cada nivel de altura (cy=0..3), partidas a ambos lados del
            # tronco para dejar el canal del tronco 100% abierto de abajo hasta la copa.
            for cy in range(4):
                py = row_plat_ty[cy]
                vis_branch = 3 if cy <= 1 else 4  # copas verdes arriba, ramas de madera abajo
                left_x = max(2, x0 + 4)
                left_w = trunk_x - left_x
                if left_w >= 2:
                    rects.append(r("COL", left_x, py, left_w, 1, 3))
                    rects.append(r("VIS", left_x, py, left_w, 1, vis_branch))
                right_x = trunk_x + 2
                right_end = min(W_TILES - 2, x0 + 36)
                right_w = right_end - right_x
                if right_w >= 2:
                    rects.append(r("COL", right_x, py, right_w, 1, 3))
                    rects.append(r("VIS", right_x, py, right_w, 1, vis_branch))

                # 4 ramas escalonadas alternadas cada 4-5 tiles (32-40 px) entre niveles,
                # alcanzables con salto simple o doble salto además de trepar el tronco.
                step_offsets = (5, 10, 15, 20) if cy == 3 else (5, 10, 15, 19)
                for idx, off in enumerate(step_offsets):
                    sy = py + off
                    # En cx pares el foso está a la izquierda (x0+8..x0+13), empezar por la derecha abajo.
                    on_right = ((idx + (1 if (cx % 2 == 0) else 0)) % 2 == 0)
                    if on_right:
                        sx = trunk_x + 2
                        sw = min(6, W_TILES - 2 - sx)
                    else:
                        sx = max(2, trunk_x - 6)
                        sw = trunk_x - sx
                    if sw >= 2:
                        rects.append(r("COL", sx, sy, sw, 1, 3))
                        rects.append(r("VIS", sx, sy, sw, 1, 4))
        else:
            # Columna final (cx=19, arena del Dragón): terrazas abiertas arriba
            for cy in range(4):
                py = row_plat_ty[cy]
                bx = x0 + 6
                bw = 26
                rects.append(r("COL", bx, py, bw, 1, 3))
                rects.append(r("VIS", bx, py, bw, 1, 3 if cy <= 1 else 4))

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
            rects.append(r("VIS", pit_x + 1, 106, 3, 1, 4))

        # Trampas de pinchos en ramas bajas (cy=2) en zonas impares, lejos del tronco
        if 3 <= cx <= 17 and (cx % 3 == 0):
            spy = row_plat_ty[2] - 1
            rects.append(r("META", x0 + 8, spy, 4, 1, 4))
            rects.append(r("VIS", x0 + 8, spy, 4, 1, 11))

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

    # Checkpoints distribuidos a lo largo de la superficie abierta (todos sobre plataforma firme)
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
            if cx == 0 and cy == 4:
                px = 264
            elif cx == 19 and cy == 4:
                px = 6144
            else:
                tx_trunk = trunk_x_for(cx)
                if tx_trunk is not None and cy < 4:
                    # Ubicar sobre la rama izquierda o derecha, siempre lejos del hueco del tronco
                    left_side = ((cx + cy) % 2 == 0)
                    if left_side:
                        px = cx * CHUNK_W * TILE + 88 + ((cx * 11 + cy * 7) % 24)
                    else:
                        px = (tx_trunk + 4) * TILE + ((cx * 13 + cy * 5) % 40)
                else:
                    px = cx * CHUNK_W * TILE + 112 + ((cx * 17 + cy * 23) % 72)
            entities.append(ent(f"pepe_z_{cx}_{cy}", "pepe_ling", px, py_px))

    # Fauna ambiental no hostil en plano trasero cruzando de largo despacio (sin ir y venir)
    entities.append("  # Fauna ambiental no hostil en plano trasero (Ciervos, Elefantes y Aves)")
    for i, cx in enumerate([1, 4, 7, 10, 13, 16]):
        px = cx * CHUNK_W * TILE + 160
        entities.append(ent(f"deer_{i}", "wildlife_deer", px, 888))
    for i, cx in enumerate([2, 5, 8, 11, 14, 17]):
        px = cx * CHUNK_W * TILE + 160
        entities.append(ent(f"elephant_{i}", "wildlife_elephant", px, 888))
    for i, cx in enumerate([0, 3, 6, 9, 12, 15, 18]):
        px = cx * CHUNK_W * TILE + 160
        py = 112 + (i % 3) * 140
        entities.append(ent(f"bird_{i}", "wildlife_bird", px, py))

    # Enemigos adicionales de variedad en copas y ruinas (murciélagos y escarabajos)
    entities.append("  # Enemigos aéreos y acorazados en copas y ruinas")
    for cx in [3, 6, 9, 12, 15, 18]:
        entities.append(ent(f"bat_a3_{cx}", "bat", cx * CHUNK_W * TILE + 160, 260))
    for cx in [4, 8, 12, 16]:
        entities.append(ent(f"crust_a3_{cx}", "crustacean", cx * CHUNK_W * TILE + 216, 696))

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
    entities.append(ent("subboss_pepe_ruinas", "boss_pepe", 3424, 512))

    # 5 Easter Eggs secretos (huevos dorados + estelas ocultas, todos sobre rama firme)
    entities.append("  # 5 Easter Eggs secretos en copas altas y ruinas")
    entities.append(ent("egg_ee_copas", "collectible", 1040, 136))
    entities.append(ent("lore_ee_copas", "lore", 1072, 136))
    entities.append(ent("egg_ee_dragon", "collectible", 2360, 880))
    entities.append(ent("lore_ee_dragon", "lore", 2392, 880))
    entities.append(ent("egg_ee_elefantes", "collectible", 4032, 136))
    entities.append(ent("lore_ee_elefantes", "lore", 4064, 136))
    entities.append(ent("egg_ee_ciervo", "collectible", 4928, 688))
    entities.append(ent("lore_ee_ciervo", "lore", 4960, 688))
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
        '  - {entity: lore_act3_intro,   trigger: interact, speaker: "LA SUPERFICIE",       text: "AL FIN EL CIELO ABIERTO!/TREPA LOS TRONCOS CON ARRIBA.|VENCE AL SUB-BOSS EN 3 GOLPES/PARA FORJAR TU ARMA."}',
        '  - {entity: lore_ee_copas,     trigger: interact, speaker: "SECRETO DE LAS COPAS", text: "DESDE AQUI SE VEN LOS CASTILLOS/QUE LOS DRAGONES QUEBRARON.|SOLO QUIEN TREPA HASTA EL CIELO/HALLA ESTE NIDO."}',
        '  - {entity: lore_ee_dragon,    trigger: interact, speaker: "CRONICA ROTA",        text: "ESTE MURO OCULTABA UNA ESCAMA/DEL PRIMER DRAGON DEL VALLE.|SEIS ESTOCADAS DOBLEGAN/A LOS SENORES DEL CIELO."}',
        '  - {entity: lore_ee_elefantes, trigger: interact, speaker: "MANADA ANCESTRAL",    text: "LOS ELEFANTES CAMINAN LIBRES/SIN TEMER A LAS SOMBRAS.|EL MUNDO VUELVE A RESPIRAR/BAJO EL SOL."}',
        '  - {entity: lore_ee_ciervo,    trigger: interact, speaker: "SENDERO DEL CIERVO",  text: "LOS CIERVOS CRUZAN EL BOSQUE/SIN MIRAR ATRAS.|SIGUE LAS COPAS HASTA LA TORRE."}',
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
