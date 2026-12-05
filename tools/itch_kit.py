#!/usr/bin/env python3
"""Genera los materiales gráficos de la página de itch.io (docs/itch/) de forma headless.

Uso: tools/itch_kit.py BUILD_DIR OUT_DIR [--font RUTA.ttf] [--no-gif]
  BUILD_DIR  carpeta de build con echo_engine y maps/world.ewmap
  OUT_DIR    salida: screenshot_1..6.png (630x500), cover.png (630x500), banner.png (960x300), gameplay.gif
Necesita xvfb-run, LIBGL_ALWAYS_SOFTWARE=1 (se fija solo), Pillow y, para el GIF, ffmpeg.
Las capturas son del juego real (sala + HUD) a x2 entero (NEAREST) recortado a 630 px de ancho.
El GIF graba ~5 s del modo `--demo` en una ventana virtual (no es una partida real: camina y salta solo).
"""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

# (archivo, x, y, leyenda ES). Salas de world.ewmap (mismas coordenadas seguras que room_shots.py).
SHOTS = [
    ("screenshot_1", 300, 336, "Jefes con patrones propios"),
    ("screenshot_2", 1440, 56, "Diálogos y lore de los huevos de dragón"),
    ("screenshot_3", 928, 336, "Catacumbas, cristales y luz dinámica"),
    ("screenshot_4", 1560, 336, "La Guarida del Wyrm"),
    ("screenshot_5", 464, 520, "Salas con ambiente propio"),
    ("screenshot_6", 1964, 152, "Un mundo conectado de 40 salas"),
]
BG = (8, 10, 18)
GOLD = (236, 190, 90)
W, H = 630, 500


def font(path, size):
    try:
        f = ImageFont.truetype(path, size) if path else ImageFont.load_default(size)
        return f
    except Exception:
        return ImageFont.load_default()


def shoot(exe, x, y, out):
    env = dict(os.environ, LIBGL_ALWAYS_SOFTWARE="1")
    subprocess.run(["xvfb-run", "-a", "-s", "-screen 0 1600x900x24", str(exe), "--frames", "30", "--start",
                    str(x), str(y), "--dump", str(out), "--nosound", "--nogamepad", "--nosave"],
                   check=True, stdout=subprocess.DEVNULL, env=env)
    return Image.open(out).convert("RGB")


def framed(img):
    """x2 NEAREST (640x360) recortado a 630x360."""
    big = img.resize((img.width * 2, img.height * 2), Image.NEAREST)
    return big.crop((5, 0, 635, 360))


def compose(img, caption, f_cap):
    canvas = Image.new("RGB", (W, H), BG)
    canvas.paste(framed(img), (0, 70))
    d = ImageDraw.Draw(canvas)
    d.rectangle((0, 0, W, 66), fill=(14, 17, 28))
    d.text((W // 2, 33), caption, font=f_cap, fill=GOLD, anchor="mm")
    d.text((W // 2, 450), "ECHO WELL", font=f_cap, fill=(200, 205, 220), anchor="mm")
    return canvas


def cover(img, f_big, f_small):
    canvas = Image.new("RGB", (W, H), BG)
    hero = img.resize((img.width * 4, img.height * 4), Image.NEAREST)  # 1280x720
    hero = hero.crop((325, 0, 955, 500))
    canvas.paste(hero, (0, 0))
    shade = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shade)
    for y in range(H):
        a = int(max(0, (y - 150) / 350) ** 1.3 * 235)
        sd.line((0, y, W, y), fill=(6, 8, 14, a))
    canvas = Image.alpha_composite(canvas.convert("RGBA"), shade).convert("RGB")
    d = ImageDraw.Draw(canvas)
    d.text((W // 2 + 3, 372), "ECHO WELL", font=f_big, fill=(0, 0, 0), anchor="mm")
    d.text((W // 2, 369), "ECHO WELL", font=f_big, fill=GOLD, anchor="mm")
    d.text((W // 2, 432), "Metroidvania 2D de huevos de dragón", font=f_small, fill=(225, 228, 240), anchor="mm")
    d.text((W // 2, 462), "Motor propio · C++20 · pixel-art 320×180", font=f_small, fill=(150, 158, 180), anchor="mm")
    return canvas


def banner(img, f_big):
    ban = Image.new("RGB", (960, 300), BG)
    hero = img.resize((img.width * 3, img.height * 3), Image.NEAREST).crop((0, 120, 960, 420))
    ban.paste(hero, (0, 0))
    over = Image.new("RGBA", (960, 300), (6, 8, 14, 150))
    ban = Image.alpha_composite(ban.convert("RGBA"), over).convert("RGB")
    d = ImageDraw.Draw(ban)
    d.text((483, 153), "ECHO WELL", font=f_big, fill=(0, 0, 0), anchor="mm")
    d.text((480, 150), "ECHO WELL", font=f_big, fill=GOLD, anchor="mm")
    return ban


def record_gif(exe, out, secs=5):
    if not shutil.which("ffmpeg"):
        print("itch_kit: sin ffmpeg, se omite el GIF", file=sys.stderr)
        return
    tmp = Path(out).with_suffix(".mp4")
    script = f"""#!/bin/bash
cd "{Path(exe).parent}"
LIBGL_ALWAYS_SOFTWARE=1 ./echo_engine --demo --scale 3 --map maps/world.ewmap --start 32 152 --nosound --nosave --nogamepad >/dev/null 2>&1 &
EP=$!
sleep 2
ffmpeg -y -loglevel error -f x11grab -video_size 960x540 -framerate 30 -i "$DISPLAY+0,0" -t {secs} -c:v libx264 -pix_fmt yuv420p "{tmp}"
kill $EP 2>/dev/null
"""
    sh = Path(out).with_suffix(".sh")
    sh.write_text(script)
    sh.chmod(0o755)
    subprocess.run(["xvfb-run", "-a", "-s", "-screen 0 960x540x24", str(sh)], check=True)
    pal = Path(out).with_suffix(".png")
    vf = "fps=12,scale=480:-1:flags=neighbor"
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", str(tmp), "-vf", vf + ",palettegen=max_colors=64", str(pal)], check=True)
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", str(tmp), "-i", str(pal), "-lavfi",
                    vf + "[x];[x][1:v]paletteuse=dither=none", str(out)], check=True)
    for p in (tmp, pal, sh):
        p.unlink(missing_ok=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("build")
    ap.add_argument("out")
    ap.add_argument("--font", default="")
    ap.add_argument("--no-gif", action="store_true")
    a = ap.parse_args()
    exe = Path(a.build) / "echo_engine"
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    f_cap = font(a.font, 26)
    f_big = font(a.font, 76)
    f_small = font(a.font, 24)
    first = None
    for name, x, y, cap in SHOTS:
        img = shoot(exe, x, y, out / f"{name}.ppm")
        (out / f"{name}.ppm").unlink()
        first = first or img
        compose(img, cap, f_cap).save(out / f"{name}.png", optimize=True)
    cover(first, f_big, f_small).save(out / "cover.png", optimize=True)
    banner(first, f_big).save(out / "banner.png", optimize=True)
    if not a.no_gif:
        record_gif(exe, out / "gameplay.gif")
    print("itch_kit: listo en", out)


if __name__ == "__main__":
    main()
