#!/usr/bin/env python3
"""Genera assets/maps/src/act3.yaml — Acto III: La Superficie (mundo abierto 20x5 = 100 zonas).

Doble de extensión que el Acto II (50 cuartos -> 100 zonas abiertas, 6400x920 px):
- Cielo abierto sin techos de catacumba, backdrop `superficie` con parallax multicapa y
  antiguos castillos rotos por dragones.
- 5 árboles gigantes icónicos bien espaciados (cx = 2, 6, 10, 14, 18) realmente trepables:
  troncos pasables (`COL=0`, `VIS=13`, `META=5 = kMetaClimb`) + ramas escalonadas cada 4-5 tiles,
  con premios en sus copas: arma nueva **Lanza Solar** (`ability_sky_weapon`), **Aves Raras**
  doradas (`wildlife_rare_bird`), **Pterosaurios / Dinosaurios Voladores** (`pterosaur`) y huevos.
- Amplios claros abiertos con colinas, ruinas y fosos entre los árboles.
- Fauna de fondo sobria: pocos **Dragones** (`wildlife_dragon`, 3) cruzando lento el cielo y
  pocos **Elefantes** (`wildlife_elephant`, 3) en la pradera, sin rebotar ida y vuelta.
- Monstruos variados: **Escupidores de Ácido** (`acid_spitter`, escupitajo verde ácido),
  **Lanzadores de Bola Gomosa** (`gum_thrower`, bola fucsia rebotadora), **Pterosaurios**
  (`pterosaur`), `pepe_ling`, `crustacean`, 2 Sub-bosses Pepe (3 golpes) y Dragón Final (6 golpes).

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

TREE_CHUNKS = (2, 6, 10, 14, 18)


def r(layer: str, x: int, y: int, w: int, h: int, tile: int) -> str:
    return f"  - {{layer: {layer}, x: {x}, y: {y}, w: {w}, h: {h}, tile: {tile}}}"


def ent(name: str, etype: str, x: int, y: int, extra: str = "") -> str:
    tail = f", {extra}" if extra else ""
    return f"  - {{name: {name}, type: {etype}, x: {x}, y: {y}{tail}}}"


def trunk_x_for(cx: int) -> int | None:
    """Columna izquierda (en tiles globales) del tronco trepable en los 5 árboles gigantes."""
    if cx in TREE_CHUNKS:
        return cx * CHUNK_W + 20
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

    row_plat_ty = {
        0: 18,   # copas altas / premios de árbol
        1: 41,   # copas medias
        2: 64,   # ramas bajas / ruinas altas
        3: 87,   # terrazas / colinas del bosque
        4: 111,  # suelo principal de la superficie
    }

    for cx in range(MAP_W_CHUNKS):
        x0 = cx * CHUNK_W
        trunk_x = trunk_x_for(cx)

        if trunk_x is not None:
            rects.append(f"  # Árbol gigante trepable #{TREE_CHUNKS.index(cx) + 1} en zona cx={cx}")
            # Tronco pasable (COL=0), corteza oscura (VIS=13) y trepable (META=5 = kMetaClimb)
            rects.append(r("VIS", trunk_x, 17, 2, 94, 13))
            rects.append(r("META", trunk_x, 17, 2, 94, 5))
            # Copa frondosa verde en lo alto del árbol (decorativa, pasable)
            rects.append(r("VIS", trunk_x - 6, 13, 14, 4, 3))
            rects.append(r("VIS", trunk_x - 4, 11, 10, 2, 3))

            # Ramas principales en cada nivel de altura, dejando libre el canal del tronco.
            for cy in range(4):
                py = row_plat_ty[cy]
                vis_branch = 3 if cy <= 1 else 4
                left_x = x0 + 6
                left_w = trunk_x - left_x
                rects.append(r("COL", left_x, py, left_w, 1, 3))
                rects.append(r("VIS", left_x, py, left_w, 1, vis_branch))
                right_x = trunk_x + 2
                right_w = (x0 + 34) - right_x
                rects.append(r("COL", right_x, py, right_w, 1, 3))
                rects.append(r("VIS", right_x, py, right_w, 1, vis_branch))

                # 4 escalones alternados cada 4-5 tiles (32-40 px) alcanzables saltando o trepando.
                step_offsets = (5, 10, 15, 20) if cy == 3 else (5, 10, 15, 19)
                for idx, off in enumerate(step_offsets):
                    sy = py + off
                    on_right = (idx % 2 == 0)
                    sx = (trunk_x + 2) if on_right else (trunk_x - 6)
                    rects.append(r("COL", sx, sy, 6, 1, 3))
                    rects.append(r("VIS", sx, sy, 6, 1, 4))
        elif 1 <= cx <= 17:
            # Claros abiertos entre árboles: colinas bajas, ruinas y plataformas de salto con cielo libre
            rects.append(f"  # Claro y ruinas abiertas zona cx={cx}")
            if cx % 2 == 1:
                # Terraza de piedra / ruina baja alcanzable con salto simple + escalón
                rects.append(r("COL", x0 + 6, 105, 8, 1, 3))
                rects.append(r("VIS", x0 + 6, 105, 8, 1, 1))
                rects.append(r("COL", x0 + 18, 99, 10, 1, 3))
                rects.append(r("VIS", x0 + 18, 99, 10, 1, 1))
            else:
                # Meseta de ruinas y arco alto opcional
                rects.append(r("COL", x0 + 12, 104, 12, 1, 3))
                rects.append(r("VIS", x0 + 12, 104, 12, 1, 1))
                rects.append(r("COL", x0 + 10, 87, 16, 1, 3))
                rects.append(r("VIS", x0 + 10, 87, 16, 1, 1))

        # Fosos de pinchos bien espaciados en algunos claros (lejos de troncos y spawn)
        if cx in (3, 5, 8, 11, 13, 16):
            pit_x = x0 + 16
            pit_w = 5
            rects.append(f"  # Foso de pinchos de superficie cx={cx}")
            rects.append(r("COL", pit_x, 111, pit_w, 1, 0))
            rects.append(r("VIS", pit_x, 111, pit_w, 1, 0))
            rects.append(r("META", pit_x, 111, pit_w, 2, 4))
            rects.append(r("VIS", pit_x, 112, pit_w, 1, 11))
            rects.append(r("COL", pit_x + 1, 106, 3, 1, 3))
            rects.append(r("VIS", pit_x + 1, 106, 3, 1, 4))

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
        ("ck_a3_copa2", 1984, 136),   # arriba en la copa del Árbol #2 (cx=6)
        ("ck_a3_ruinas", 3240, 880),
        ("ck_a3_copa4", 4544, 136),   # arriba en la copa del Árbol #4 (cx=14)
        ("ck_a3_arena", 6096, 880),
    ]
    for name, x, y in checkpoints:
        entities.append(ent(name, "checkpoint", x, y))

    # Variedad de monstruos en claros, ruinas y árboles (escupidores ácidos, lanzadores gomosos,
    # pterosaurios, Pepe-lings y escarabajos acorazados)
    entities.append("  # Escupidores de Ácido (disparan escupitajo verde ácido que saca 1 vida)")
    for cx in [1, 3, 5, 7, 9, 11, 13, 15, 17, 18]:
        # Mantener siempre sobre suelo firme, lejos de fosos de pinchos (pit_x = x0+16 -> +128..+168)
        local_x = 76 if cx in (3, 5, 11, 13) else 120
        px = cx * CHUNK_W * TILE + local_x
        entities.append(ent(f"acid_{cx}", "acid_spitter", px, 888))

    entities.append("  # Lanzadores de Bola Gomosa (bola fucsia que rebota y saca 1 vida)")
    for cx in [2, 4, 6, 8, 10, 12, 14, 16]:
        px = cx * CHUNK_W * TILE + 236
        entities.append(ent(f"gum_{cx}", "gum_thrower", px, 888))
    # Algunos lanzadores en ruinas elevadas para variar alturas
    entities.append(ent("gum_ruina_4", "gum_thrower", 4 * CHUNK_W * TILE + 144, 696))
    entities.append(ent("gum_ruina_12", "gum_thrower", 12 * CHUNK_W * TILE + 144, 696))

    entities.append("  # Pterosaurios / Dinosaurios Voladores en copas altas y cielos abiertos")
    pterosaurs = [
        ("pterosaur_arbol1", 2 * CHUNK_W * TILE + 160, 260),
        ("pterosaur_arbol2", 6 * CHUNK_W * TILE + 160, 220),
        ("pterosaur_arbol3", 10 * CHUNK_W * TILE + 160, 116),
        ("pterosaur_cielo12", 12 * CHUNK_W * TILE + 160, 560),
        ("pterosaur_arbol4", 14 * CHUNK_W * TILE + 160, 240),
        ("pterosaur_arbol5", 18 * CHUNK_W * TILE + 160, 116),
    ]
    for name, x, y in pterosaurs:
        entities.append(ent(name, "pterosaur", x, y))

    entities.append("  # Pepe-lings repartidos en algunos claros y ramas")
    for cx in [0, 3, 5, 7, 9, 11, 13, 15, 17, 19]:
        px = 264 if cx == 0 else (6144 if cx == 19 else cx * CHUNK_W * TILE + 220)
        entities.append(ent(f"pepe_z_{cx}", "pepe_ling", px, 888))
    # Un par en ramas bajas de los árboles gigantes
    entities.append(ent("pepe_rama_6", "pepe_ling", 6 * CHUNK_W * TILE + 104, 512))
    entities.append(ent("pepe_rama_14", "pepe_ling", 14 * CHUNK_W * TILE + 224, 512))

    entities.append("  # Escarabajos acorazados en terrazas y ruinas")
    for cx in [4, 8, 12, 16]:
        entities.append(ent(f"crust_a3_{cx}", "crustacean", cx * CHUNK_W * TILE + 144, 832))

    # Fauna ambiental sobria en plano trasero: pocos Dragones en el cielo, pocos Elefantes abajo
    # y 2 Aves Raras doradas sobrevolando las copas de los árboles #2 y #4.
    entities.append("  # Fauna ambiental: 3 Dragones en el cielo, 3 Elefantes en pradera, 2 Aves Raras en copas")
    entities.append(ent("dragon_bg_0", "wildlife_dragon", 3 * CHUNK_W * TILE + 160, 220))
    entities.append(ent("dragon_bg_1", "wildlife_dragon", 10 * CHUNK_W * TILE + 160, 180))
    entities.append(ent("dragon_bg_2", "wildlife_dragon", 17 * CHUNK_W * TILE + 160, 240))
    entities.append(ent("elephant_0", "wildlife_elephant", 4 * CHUNK_W * TILE + 160, 888))
    entities.append(ent("elephant_1", "wildlife_elephant", 11 * CHUNK_W * TILE + 160, 888))
    entities.append(ent("elephant_2", "wildlife_elephant", 16 * CHUNK_W * TILE + 160, 888))
    entities.append(ent("rare_bird_0", "wildlife_rare_bird", 6 * CHUNK_W * TILE + 168, 126))
    entities.append(ent("rare_bird_1", "wildlife_rare_bird", 14 * CHUNK_W * TILE + 168, 126))

    # Mecanismos de superficie: plataformas móviles, bloques espectrales y muros rompibles
    entities.append("  # Mecanismos de superficie")
    entities.append(ent("mover_a3_1", "mover", 920, 760, "w: 4, h: 1, to_x: 1120, to_y: 760, speed: 46, pause: 0.4, tile: 6"))
    entities.append(ent("mover_a3_2", "mover", 2560, 760, "w: 4, h: 1, to_x: 2740, to_y: 760, speed: 52, pause: 0.4, tile: 6"))
    entities.append(ent("rb_a3_1", "reveal_block", 4480, 184))
    entities.append(ent("rb_a3_2", "reveal_block", 4520, 184))
    entities.append(ent("bw_a3_secret1", "break_wall", 2320, 864))

    # 2 Sub-bosses Pepe (3 estocadas -> desbloquean el arma del héroe)
    entities.append("  # Sub-bosses Pepe (3 estocadas -> desbloquean el arma del héroe)")
    entities.append(ent("subboss_pepe_claro", "boss_pepe", 460, 888))
    entities.append(ent("subboss_pepe_ruinas", "boss_pepe", 3424, 512))

    # Premios en las copas de los 5 árboles gigantes + 5 Easter Eggs secretos
    entities.append("  # Premios en las copas de los 5 árboles (Lanza Solar + Ave Rara + Pterosaurios + 5 huevos)")
    # Árbol #1 (cx=2): Arma nueva Lanza Solar en la copa alta
    entities.append(ent("rel_a3_sky_weapon", "ability_sky_weapon", 2 * CHUNK_W * TILE + 224, 136))
    entities.append(ent("lore_ee_arma", "lore", 2 * CHUNK_W * TILE + 104, 136))
    # Árbol #2 (cx=6): Ave Rara dorada + huevo secreto en la copa
    entities.append(ent("egg_ee_ave_rara", "collectible", 6 * CHUNK_W * TILE + 224, 136))
    entities.append(ent("lore_ee_ave_rara", "lore", 6 * CHUNK_W * TILE + 256, 136))
    # Ruinas del suelo (cx=7): huevo oculto tras muro rompible
    entities.append(ent("egg_ee_dragon", "collectible", 2360, 880))
    entities.append(ent("lore_ee_dragon", "lore", 2392, 880))
    # Árbol #3 (cx=10): Pterosaurio custodiando huevo secreto en la copa
    entities.append(ent("egg_ee_dino", "collectible", 10 * CHUNK_W * TILE + 224, 136))
    entities.append(ent("lore_ee_dino", "lore", 10 * CHUNK_W * TILE + 256, 136))
    # Árbol #4 (cx=14): Ave Rara dorada + huevo secreto en la copa
    entities.append(ent("egg_ee_nido", "collectible", 14 * CHUNK_W * TILE + 224, 136))
    entities.append(ent("lore_ee_nido", "lore", 14 * CHUNK_W * TILE + 256, 136))
    # Árbol #5 (cx=18): Pterosaurio custodiando último huevo secreto
    entities.append(ent("egg_ee_torre", "collectible", 18 * CHUNK_W * TILE + 104, 136))
    entities.append(ent("lore_ee_torre", "lore", 18 * CHUNK_W * TILE + 224, 136))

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
        '  - {entity: lore_act3_intro,   trigger: interact, speaker: "LA SUPERFICIE",       text: "EL CIELO ABIERTO! TREPA LOS 5 ARBOLES/CON ARRIBA PARA HALLAR PREMIOS.|ESQUIVA ACIDO Y BOLAS GOMOSAS."}',
        '  - {entity: lore_ee_arma,      trigger: interact, speaker: "LANZA SOLAR",         text: "EN ESTA COPA REPOSA LA LANZA SOLAR:/DISPARA ORBES DE LUZ CON F O J.|ATRAVIESA LAS ALTURAS Y DERRIBA DINOS."}',
        '  - {entity: lore_ee_ave_rara,  trigger: interact, speaker: "AVE RARA DORADA",     text: "SOLO QUIEN TREPA HASTA LAS NUBES/VE VOLAR AL AVE RARA DEL VALLE.|SU PLUMA CUSTODIA ESTE HUEVO."}',
        '  - {entity: lore_ee_dragon,    trigger: interact, speaker: "DRAGONES DEL CIELO",  text: "POCOS DRAGONES SURCAN EL HORIZONTE/SOBRE LOS CASTILLOS QUEBRADOS.|SEIS ESTOCADAS DOBLEGAN AL ULTIMO."}',
        '  - {entity: lore_ee_dino,      trigger: interact, speaker: "REINO ALADO",         text: "UN DINOSAURIO VOLADOR VIGILA/LAS COPAS MAS ALTAS DEL BOSQUE.|GOLPEALO EN PICADA O CON TU LANZA."}',
        '  - {entity: lore_ee_nido,      trigger: interact, speaker: "NIDO DE LAS NUBES",   text: "OTRA AVE RARA ANIDA SOBRE/LAS RUINAS QUE TOCAN EL SOL.|EL MUNDO VUELVE A RESPIRAR."}',
        '  - {entity: lore_ee_torre,     trigger: interact, speaker: "CORONA DE LA RUINA",  text: "HAS DOMINADO CIELO Y RAICES:/CINCO ARBOLES, CINCO SECRETOS.|ADELANTE ESPERA EL ULTIMO DRAGON."}',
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
        print(f"gen_act3: {args.check} OK (100 zonas abiertas, 5 arboles)")
        return 0
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(content, encoding="utf-8", newline="\n")
        print(f"gen_act3: {args.output} ({len(content)} bytes, 100 zonas abiertas, 5 arboles)")
        return 0
    sys.stdout.write(content)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
