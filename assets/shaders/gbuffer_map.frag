#version 330 core
// Geometry pass: tiles COL/VIS/FG del vecindario 3×3 (textura RGB8UI 120×69) + marcadores
// (player, entidades, cuerpos Verlet) + superficie de agua. Coordenadas de mundo en px, y hacia abajo.
// Detrás de todo, el fondo procedural de cada chunk (backdrop, sección BACKDROP del .ewmap).
// Salidas extra: o_albedo.a = respuesta a la luz del player (1 = normal, 0 = fondo) y
// o_normal.a = 1 - emisión (luz propia del fondo: gotas, luciérnagas, antorchas...).
in vec2 v_uv;
layout(location = 0) out vec4 o_albedo;
layout(location = 1) out vec4 o_normal;
uniform usampler2D u_tiles;
uniform sampler2D u_atlas;  // 128×128 RGBA8: 16×16 tiles de 8×8, id = VIS; A = altura
uniform sampler2D u_sprites; // 256×128 RGBA8: 16×8 celdas de 16×16, A = relieve (>0.94 auto-emisión)
uniform float u_time;
uniform vec2 u_cam;    // esquina superior izquierda de la vista (px mundo)
uniform vec2 u_chunk;  // origen del vecindario 3×3 de chunks (120×69 tiles, px mundo)
uniform int u_marker_count;
uniform vec4 u_markers[48];        // x, y, radio, forma
uniform vec3 u_marker_colors[48];
uniform int u_sprite_count;
uniform vec4 u_sprite_rect[16];    // (x, y, col_signed, row_signed)
uniform vec4 u_sprite_tint[16];    // (r, g, b, emit_boost)
uniform int u_player_sprite_idx;
uniform vec2 u_player_squash;
uniform int u_hero_presence;
uniform int u_water_count;         // cuerpos de agua (máx. 4)
uniform int u_water_cols[4];
uniform vec4 u_water_rect[4];      // x, y reposo, w, y fondo
uniform float u_water[256];        // superficie por columna (px mundo), stride 64 por cuerpo
uniform int u_mover_count;         // plataformas móviles (máx. 8)
uniform vec4 u_mover_rect[8];      // x, y, w, h (px mundo, esquina sup. izq.)
uniform float u_mover_fam[8];      // familia de atlas 1..15
uniform int u_hazard_count;        // franjas de pinchos pixel-art (máx. 32)
uniform vec4 u_hazards[32];        // (x0, y0, w_px, dir: +1 suelo, -1 techo)
uniform int u_boss_count;          // bosses pixel-art (máx. 4)
uniform vec4 u_boss_rect[4];       // (x_center, y_feet, w, h)
uniform vec4 u_boss_state[4];      // (kind: 0=coloso1, 1=coloso2, 2=wyrm; dir; phase; hits)

// ---------------------------------------------------------------------------------------------
// Fondos (backdrops) procedurales por chunk: tema = u_bg_theme[vecindario 3×3] (ew::map::BackdropTheme).
// Todo en px enteros (pixel art, sin texturas). Capa "cerca" pegada al mundo y capa "lejos" con
// parallax 0.35 respecto del origen del chunk. Devuelve albedo + altura (para normales) y emisión.
uniform int u_bg_theme[9];
uniform int u_bg_seed[9];
uniform int u_foliage;
uniform float u_wind_gust;
uniform int u_wind_imp_count;
uniform vec4 u_wind_imp[4];

float hash12(vec2 p) {
  vec3 p3 = fract(vec3(p.xyx) * 0.1031);
  p3 += dot(p3, p3.yzx + 33.33);
  return fract((p3.x + p3.y) * p3.z);
}
float vnoise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
}
// Ladrillos con traba: x = hash del ladrillo, y = distancia al borde (px), z = fila.
vec3 bricks(vec2 p, vec2 sz, float seed) {
  float row = floor(p.y / sz.y);
  vec2 q = vec2(p.x + mod(row, 2.0) * sz.x * 0.5, p.y);
  vec2 cell = floor(q / sz);
  vec2 f = q - cell * sz;
  float e = min(min(f.x, sz.x - 1.0 - f.x), min(f.y, sz.y - 1.0 - f.y));
  return vec3(hash12(cell + seed * 1.37), e, row);
}
float q4(float x) { return floor(clamp(x, 0.0, 0.999) * 4.0) / 4.0; }  // 4 tonos (look pixel art)
// Dither ordenado 4×4 (Bayer) para degradés sin banding suave.
float bayer4(vec2 p) {
  ivec2 i = ivec2(mod(p, 4.0));
  int m[16] = int[](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
  return (float(m[i.y * 4 + i.x]) + 0.5) / 16.0;
}
float bevel(float e) { return e < 1.0 ? 0.0 : (e < 2.0 ? 0.6 : 1.0); }

// Brisa global (ola viajera equivalente a wind.hpp) + ráfagas/impulsos locales.
float wind_sway(vec2 wpos, float seed) {
  if (u_foliage == 0) return 0.0;
  float wave = 0.68 * sin(0.055 * wpos.x - 2.15 * u_time + seed * 0.73) +
               0.32 * sin(0.115 * wpos.x - 3.45 * u_time + seed * 1.37);
  float sway = wave * clamp(u_wind_gust, 0.35, 1.85);
  int imp_n = clamp(u_wind_imp_count, 0, 4);
  for (int i = 0; i < imp_n; ++i) {
    vec4 imp = u_wind_imp[i];
    if (imp.w > 0.0) {
      vec2 d = wpos - imp.xy;
      float dist = length(d);
      if (dist < imp.w) {
        float falloff = 1.0 - dist / imp.w;
        float push_out = sign(wpos.x - imp.x) * 0.65;
        sway += (imp.z + push_out) * falloff;
      }
    }
  }
  return sway;
}

// Paleta de 3 tonos (root, mid, tip) para pasto y enredaderas según tema del chunk.
void grass_palette(int theme, out vec3 root, out vec3 mid, out vec3 tip) {
  if (theme == 16) {
    // superficie: pasto verde vivo de bosque iluminado por el sol
    root = vec3(0.06, 0.22, 0.08);
    mid  = vec3(0.14, 0.46, 0.16);
    tip  = vec3(0.38, 0.74, 0.26);
  } else if (theme == 14) {
    // aqueduct: algas subacuáticas verde-azulado profundo
    root = vec3(0.04, 0.14, 0.18);
    mid  = vec3(0.08, 0.34, 0.40);
    tip  = vec3(0.20, 0.62, 0.66);
  } else if (theme == 15) {
    // tower: liquen pálido con eco violáceo
    root = vec3(0.12, 0.10, 0.18);
    mid  = vec3(0.26, 0.22, 0.40);
    tip  = vec3(0.52, 0.46, 0.74);
  } else if (theme == 10 || theme == 12 || theme == 13 || theme == 4) {
    // cripta / santuario / abismo / cisterna: verde-azulado espectral
    root = vec3(0.07, 0.20, 0.22);
    mid  = vec3(0.14, 0.42, 0.44);
    tip  = vec3(0.30, 0.72, 0.68);
  } else if (theme == 3 || theme == 11 || theme == 8) {
    // grieta / guarida / arena: oliva-ocre con punta ámbar
    root = vec3(0.16, 0.17, 0.08);
    mid  = vec3(0.34, 0.36, 0.14);
    tip  = vec3(0.70, 0.54, 0.20);
  } else if (theme == 7) {
    // invertido: índigo-lavanda
    root = vec3(0.14, 0.11, 0.28);
    mid  = vec3(0.30, 0.24, 0.56);
    tip  = vec3(0.58, 0.48, 0.86);
  } else {
    // pozo / raices / nido / cueva / engranajes: verde musgo
    root = vec3(0.08, 0.22, 0.13);
    mid  = vec3(0.18, 0.44, 0.24);
    tip  = vec3(0.36, 0.70, 0.38);
  }
}

// Partícula de 1 px en una grilla de celdas `cell`, que se mueve con `vel` (px/s).
float motes(vec2 p, float cell, vec2 vel, float seed, float density) {
  vec2 pp = p - vel * u_time;
  vec2 c = floor(pp / cell);
  float h = hash12(c + seed);
  if (h > density) return 0.0;
  vec2 pos = c * cell + floor(vec2(hash12(c + seed + 3.1), hash12(c + seed + 7.7)) * (cell - 2.0)) + 1.0;
  pos.x += floor(sin(u_time * 1.3 + h * 40.0) * 2.0);
  vec2 d = abs(floor(pp) - pos);
  float tw = 0.6 + 0.4 * sin(u_time * 3.0 + h * 60.0);
  return (d.x < 0.5 && d.y < 0.5) ? tw : 0.0;
}

// q = px dentro del chunk (0..320, 0..184), f = q con parallax (capa lejana), s = seed.
// Devuelve vec4(albedo, altura 0..1); emit = 0..1 (luz propia, no depende del player).
vec4 bg_cueva(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  vec3 b = bricks(q + vec2(floor(vnoise(q * 0.05 + s) * 4.0), 0.0), vec2(24.0, 12.0), s);
  float n = vnoise(q * 0.25 + s);
  vec3 c = vec3(0.15, 0.17, 0.23) * (0.7 + 0.3 * q4(b.x)) * (0.85 + 0.15 * n);
  if (b.y < 1.0) c = vec3(0.05, 0.05, 0.08);
  return vec4(c, bevel(b.y) * (0.8 + 0.2 * n));
}

vec4 bg_pozo(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  vec3 b = bricks(q, vec2(16.0, 8.0), s);
  float u = q.x / 320.0 * 2.0 - 1.0;
  float cyl = 1.0 - 0.65 * u * u;  // pared curva del pozo: más clara al centro
  vec3 c = vec3(0.12, 0.19, 0.21) * (0.75 + 0.25 * q4(b.x)) * cyl;
  float h = bevel(b.y);
  if (b.y < 1.0) c = vec3(0.03, 0.06, 0.07);
  // musgo abajo
  float moss = vnoise(q * vec2(0.2, 0.4) + s) + (q.y - 120.0) / 80.0;
  if (moss > 0.9 && b.y >= 1.0) c = mix(c, vec3(0.10, 0.22, 0.10), 0.7);
  // haz de luz desde la boca del pozo (capa lejana, dither)
  float half_w = 36.0 + f.y * 0.18;
  float band = 1.0 - smoothstep(half_w - 10.0, half_w, abs(f.x - 160.0 - 12.0 * sin(s)));
  float fall = clamp(1.0 - f.y / 184.0, 0.0, 1.0);
  if (band * fall * 0.8 > bayer4(q)) { c = mix(c, vec3(0.45, 0.62, 0.62), 0.22); emit = 0.12 * fall; }
  // gotas que caen (1×2 px)
  for (int i = 0; i < 4; ++i) {
    float x = floor(20.0 + hash12(vec2(float(i), s)) * 280.0);
    float y = mod(u_time * 70.0 + hash12(vec2(s, float(i))) * 400.0, 260.0) - 20.0;
    if (abs(q.x - x) < 0.5 && q.y >= y && q.y < y + 2.0) { c = vec3(0.55, 0.85, 0.95); emit = 0.8; }
  }
  return vec4(c, h);
}

vec4 bg_raices(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  float n = vnoise(q * 0.12 + s), n2 = vnoise(q * 0.5 + s * 3.0);
  vec3 c = vec3(0.13, 0.10, 0.07) * (0.7 + 0.3 * q4(n)) * (0.9 + 0.1 * q4(n2));
  float h = 0.3 + 0.3 * n2;
  if (hash12(floor(q / 3.0) + s) > 0.985) { c *= 1.6; h = 0.9; }  // piedritas
  // troncos lejanos (silueta oscura con parallax)
  float tx = mod(f.x + s * 37.0, 110.0);
  if (abs(tx - 55.0) < 9.0 + 3.0 * sin(f.y * 0.04 + s)) c = mix(c, vec3(0.05, 0.06, 0.04), 0.75);
  // raíces colgantes: una por banda de 10 px, largo y ondulación al azar
  float k = floor(q.x / 10.0);
  float hk = hash12(vec2(k, s));
  float len = 30.0 + hk * 120.0;
  float cx = k * 10.0 + 5.0 + floor(sin(q.y * 0.06 + hk * 20.0) * 3.0);
  float wdt = mix(2.5, 0.8, q.y / len);
  if (q.y < len && abs(q.x - cx) < wdt) { c = vec3(0.22, 0.15, 0.08) * (0.8 + 0.2 * hk); h = 1.0; }
  // esporas que flotan
  float m = motes(q, 22.0, vec2(4.0, -6.0), s, 0.12);
  if (m > 0.0) { c = vec3(0.75, 0.90, 0.45); emit = 0.7 * m; }
  return vec4(c, h);
}

vec4 bg_grieta(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  float n = vnoise(q * 0.08 + s);
  vec3 c = vec3(0.16, 0.08, 0.10) * (0.7 + 0.3 * q4(n));
  float h = 0.4 + 0.4 * n;
  // grietas: bordes de Voronoi (F2 - F1)
  vec2 g = q / 44.0, gi = floor(g);
  float d1 = 9.0, d2 = 9.0;
  for (int y = -1; y <= 1; ++y)
    for (int x = -1; x <= 1; ++x) {
      vec2 o = gi + vec2(x, y);
      vec2 pt = o + vec2(hash12(o + s), hash12(o + s + 5.3));
      float d = length(g - pt);
      if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
    }
  float edge = (d2 - d1) * 44.0;
  if (edge < 1.6) {
    c = vec3(0.04, 0.02, 0.03); h = 0.0;
    // brasas tenues y entrecortadas (no compiten con los pinchos rojos del primer plano)
    if (edge < 0.6 && vnoise(q * 0.15 + s) > 0.45) {
      float pulse = 0.5 + 0.5 * sin(u_time * 1.7 + hash12(gi + s) * 6.28);
      c = vec3(0.55, 0.26, 0.10); emit = 0.10 + 0.12 * pulse;
    }
  }
  // estalactitas lejanas
  float k = floor(f.x / 14.0);
  float L = 10.0 + hash12(vec2(k, s + 2.0)) * 50.0;
  float dx = abs(f.x - k * 14.0 - 7.0);
  if (f.y < L * (1.0 - dx / 7.0)) { c = vec3(0.07, 0.035, 0.045); h = 0.2; emit = 0.0; }
  return vec4(c, h);
}

float pipe_h(float d, float r) { return d < r ? sqrt(1.0 - (d * d) / (r * r)) : -1.0; }
vec4 bg_cisterna(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  vec3 b = bricks(q, vec2(32.0, 16.0), s);
  vec3 c = vec3(0.12, 0.15, 0.20) * (0.75 + 0.25 * q4(b.x));
  float h = bevel(b.y);
  if (b.y < 1.0) c = vec3(0.04, 0.05, 0.07);
  // marcas del nivel del agua (bajo / alto) y verdín por debajo
  if (q.y > 128.0) c = mix(c, vec3(0.07, 0.14, 0.12), 0.45);
  if (abs(q.y - 128.0) < 1.0 || abs(q.y - 104.0) < 0.6) c = vec3(0.20, 0.27, 0.24);
  // caño horizontal con bridas y caño vertical
  float px = 72.0 + mod(s * 53.0, 176.0);
  float hp = pipe_h(abs(q.y - 44.0), 5.0);
  if (hp >= 0.0) {
    bool fl = mod(q.x + 8.0, 64.0) < 4.0;
    c = vec3(0.20, 0.22, 0.24) * (0.6 + 0.4 * hp) * (fl ? 1.25 : 1.0); h = hp;
  }
  float hv = pipe_h(abs(q.x - px), 4.0);
  if (hv >= 0.0 && q.y < 44.0) { c = vec3(0.19, 0.21, 0.23) * (0.6 + 0.4 * hv); h = hv; }
  // gota desde una brida
  float dx = floor(px + 32.0);
  float y = mod(u_time * 60.0 + s * 17.0, 160.0) + 50.0;
  if (abs(q.x - dx) < 0.5 && q.y >= y && q.y < y + 2.0) { c = vec3(0.55, 0.85, 0.95); emit = 0.8; }
  return vec4(c, h);
}

vec4 bg_nido(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  vec3 b = bricks(q, vec2(12.0, 6.0), s);
  vec3 c = vec3(0.20, 0.14, 0.09) * (0.75 + 0.25 * q4(b.x));
  float h = bevel(b.y) * 0.8;
  if (b.y < 1.0) c = vec3(0.07, 0.05, 0.03);
  // nichos con arco cada 64 px; algunos con huevo
  float k = floor((q.x + 8.0) / 64.0);
  vec2 nc = vec2(k * 64.0 + 24.0, 84.0);
  vec2 d = q - nc;
  bool in_rect = abs(d.x) < 13.0 && d.y > -6.0 && d.y < 22.0;
  bool in_arch = d.y <= -6.0 && length(vec2(d.x, d.y + 6.0)) < 13.0;
  if (in_rect || in_arch) {
    c = vec3(0.06, 0.04, 0.03); h = 0.1;
    float he = hash12(vec2(k, s + 9.0));
    vec2 e = (q - vec2(nc.x, nc.y + 13.0)) / vec2(5.0, 7.0);
    e.x *= 1.0 + 0.15 * clamp(-e.y, 0.0, 1.0);
    if (he > 0.3 && dot(e, e) < 1.0) {
      // huevo con dibujo (franjas / puntos según el nicho)
      vec3 shell = mix(vec3(0.55, 0.47, 0.33), vec3(0.42, 0.50, 0.55), step(0.65, he));
      float pat = he > 0.65 ? step(0.5, fract((q.y - nc.y) / 4.0)) : step(0.8, hash12(floor(q / 2.0)));
      c = shell * (0.8 + 0.2 * pat); h = sqrt(max(0.0, 1.0 - dot(e, e)));
    }
  } else if ((abs(d.x) < 15.0 && abs(d.x) >= 13.0 && d.y > -6.0 && d.y < 22.0) ||
             (d.y <= -6.0 && abs(length(vec2(d.x, d.y + 6.0)) - 14.0) < 1.0)) {
    c = vec3(0.30, 0.22, 0.12); h = 1.0;  // marco del nicho
  }
  // luciérnagas
  float m = motes(q, 30.0, vec2(3.0 * sin(u_time * 0.3 + s), -2.0), s, 0.4);
  if (m > 0.0) { c = vec3(1.0, 0.90, 0.45); emit = 0.9 * m; }
  return vec4(c, h);
}

vec4 bg_engranajes(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  // paneles remachados
  vec2 cell = floor(q / vec2(40.0, 24.0)), pf = q - cell * vec2(40.0, 24.0);
  vec3 c = vec3(0.14, 0.10, 0.07) * (0.8 + 0.2 * q4(hash12(cell + s)));
  float h = 0.6;
  if (pf.x < 1.0 || pf.y < 1.0) { c = vec3(0.05, 0.04, 0.03); h = 0.0; }
  vec2 rv = min(pf, vec2(40.0, 24.0) - pf);
  if (abs(rv.x - 4.0) < 1.0 && abs(rv.y - 4.0) < 1.0) { c = vec3(0.24, 0.18, 0.12); h = 1.0; }
  // engranajes lejanos que giran
  for (int i = 0; i < 3; ++i) {
    float fi = float(i);
    vec2 ctr = vec2(50.0 + fi * 110.0 + hash12(vec2(fi, s)) * 30.0, 40.0 + hash12(vec2(s, fi)) * 100.0);
    float R = 26.0 + hash12(vec2(fi + 4.0, s)) * 22.0;
    float teeth = floor(R / 4.0);
    float dir = mod(fi, 2.0) < 1.0 ? 1.0 : -1.0;
    vec2 d = f - ctr;
    float r = length(d);
    float a = atan(d.y, d.x) + dir * u_time * (12.0 / R);
    float tooth = step(0.5, fract(a * teeth / 6.2831853)) * 4.0;
    float spokes = abs(fract(a * 3.0 / 6.2831853 + 0.5) - 0.5) * r;  // 6 rayos
    bool body = r < R + tooth && (r < R * 0.32 || r > R * 0.72 || spokes < 3.0) && r > 3.0;
    if (body) { c = vec3(0.075, 0.06, 0.05) * (r > R - 1.0 && tooth > 0.0 ? 1.4 : 1.0); h = 0.3; }
  }
  // cadenas que bajan
  for (int i = 0; i < 2; ++i) {
    float x = 30.0 + float(i) * 250.0 + floor(mod(s * 11.0, 20.0));
    float y = q.y + u_time * 8.0 * (i == 0 ? 1.0 : -1.0);
    float ly = mod(y, 8.0);
    vec2 d = vec2(q.x - x, ly - 4.0);
    bool flat_link = mod(floor(y / 8.0), 2.0) < 1.0;
    float ring = flat_link ? abs(length(d / vec2(3.0, 4.0)) - 1.0) : (abs(d.x) < 0.6 && abs(d.y) < 4.0 ? 0.0 : 9.0);
    if (ring < 0.3) { c = vec3(0.26, 0.20, 0.13); h = 1.0; }
  }
  return vec4(c, h);
}

vec4 bg_invertido(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  float m = abs(q.y - 92.0);  // espejado techo / piso
  vec3 b = bricks(vec2(q.x, m), vec2(20.0, 10.0), s);
  vec3 c = vec3(0.12, 0.10, 0.20) * (0.75 + 0.25 * q4(b.x));
  float h = bevel(b.y) * 0.7;
  if (b.y < 1.0) c = vec3(0.04, 0.03, 0.08);
  // franja central más oscura con estrellas (el "vacío" entre los dos pisos)
  if (m < 34.0) {
    c = vec3(0.05, 0.04, 0.10); h = 0.0;
    if (hash12(floor(f) + s) > 0.997) { c = vec3(0.8, 0.75, 1.0); emit = 0.6; }
  }
  // columnas espejadas cada 48 px (fuste + capitel), desde techo y piso hacia el medio
  float k = mod(q.x + mod(s * 13.0, 48.0), 48.0) - 24.0;
  if (m >= 34.0 && abs(k) < 6.0) { c = vec3(0.18, 0.15, 0.28) * (0.8 + 0.2 * (1.0 - abs(k) / 6.0)); h = 1.0 - abs(k) / 6.0; }
  if (m >= 34.0 && m < 40.0 && abs(k) < 9.0) { c = vec3(0.22, 0.19, 0.33); h = 1.0; }
  // polvo que "cae" hacia arriba
  float p = motes(q, 18.0, vec2(0.0, -18.0), s, 0.3);
  if (p > 0.0) { c = vec3(0.80, 0.70, 1.0); emit = 0.7 * p; }
  return vec4(c, h);
}

vec4 bg_arena(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  vec3 b = bricks(q, vec2(20.0, 10.0), s);
  vec3 c = vec3(0.17, 0.07, 0.07) * (0.75 + 0.25 * q4(b.x));
  float h = bevel(b.y);
  if (b.y < 1.0) c = vec3(0.06, 0.02, 0.02);
  // arcada lejana de coliseo (dos pisos)
  for (int tier = 0; tier < 2; ++tier) {
    float per = tier == 0 ? 56.0 : 40.0, rad = tier == 0 ? 20.0 : 13.0, top = tier == 0 ? 84.0 : 28.0;
    float k = mod(f.x + per * 0.5, per) - per * 0.5;
    float bottom = tier == 0 ? 150.0 : 56.0;
    bool hole = abs(k) < rad && f.y < bottom && (f.y > top || length(vec2(k, f.y - top)) < rad);
    if (hole) { c = vec3(0.05, 0.02, 0.03); h = 0.0; }
  }
  // sello de la bestia en el centro: anillo + ojo
  vec2 d = q - vec2(160.0, 70.0);
  float r = length(d);
  float pulse = 0.5 + 0.5 * sin(u_time * 0.9);
  if (abs(r - 30.0) < 1.5 || abs(r - 25.0) < 0.7) { c = vec3(0.45, 0.30, 0.10); h = 1.0; emit = 0.08 + 0.08 * pulse; }
  vec2 e = d / vec2(16.0, 7.0);
  float lid = abs(d.y) - 7.0 * (1.0 - (d.x * d.x) / 256.0);
  if (lid < 0.0 && abs(d.x) < 16.0) {
    c = vec3(0.30, 0.18, 0.08); h = 0.8;
    if (r < 4.5) { c = vec3(0.95, 0.40, 0.15); emit = 0.25 + 0.3 * pulse; }
  }
  // antorchas a los costados (soporte + llama que titila)
  for (int i = 0; i < 2; ++i) {
    vec2 tp = vec2(i == 0 ? 44.0 : 276.0, 96.0);
    vec2 t = q - tp;
    if (abs(t.x) < 1.5 && t.y > 0.0 && t.y < 10.0) { c = vec3(0.22, 0.14, 0.08); h = 1.0; }
    float fl = vnoise(vec2(q.x * 0.6, q.y * 0.4 + u_time * 9.0) + float(i) * 10.0);
    vec2 ft = vec2(t.x, t.y + 4.0) / vec2(3.0, 6.0);
    if (dot(ft, ft) < 0.6 + 0.6 * fl && t.y < 0.0) { c = mix(vec3(1.0, 0.45, 0.12), vec3(1.0, 0.85, 0.4), fl); emit = 1.0; }
  }
  return vec4(c, h);
}

// 10: Cripta Dracónica — arcos góticos de pizarra, nichos funerarios y braseros violetas
vec4 bg_cripta(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  float h = 0.0;
  float col_x = mod(q.x, 64.0);
  float mor = (mod(q.y, 12.0) < 1.0 || mod(q.x + floor(q.y / 12.0) * 10.0, 20.0) < 1.0) ? 0.0 : 1.0;
  vec3 c = mix(vec3(0.04, 0.04, 0.06), vec3(0.08, 0.08, 0.12), mor * (0.65 + 0.35 * vnoise(q * 0.08)));
  // arcos apuntados cada 64 px
  float ax = abs(col_x - 32.0);
  float arch_y = 34.0 + sqrt(max(0.0, 26.0 * 26.0 - ax * ax)) * 0.85;
  if (ax > 21.0 && q.y > 32.0) {
    c = vec3(0.11, 0.10, 0.15);
    h = 0.55;
  } else if (q.y < arch_y && q.y > 26.0 && ax < 18.0) {
    // hueco profundo del nicho con reliquia tenue
    c = vec3(0.03, 0.03, 0.05);
    if (abs(ax - 0.0) < 3.5 && q.y > 72.0 && q.y < 86.0) {
      c = vec3(0.16, 0.14, 0.20);
      h = 0.4;
    }
  }
  // estandartes rasgados + fuego espectral tenue en columnas alternas (mecidos por la brisa)
  float by_t = clamp((q.y - 42.0) / 34.0, 0.0, 1.0);
  float b_sway = (u_foliage > 0) ? floor(wind_sway(q, s) * by_t * 1.35 + 0.5) : 0.0;
  float banner_x = abs(mod(q.x - b_sway + 32.0, 128.0) - 64.0);
  if (banner_x < 4.5 && q.y > 42.0 && q.y < 76.0 - mod(banner_x, 3.0) * 2.0) {
    c = vec3(0.16, 0.06, 0.09);
    h = 0.6;
  }
  for (int i = 0; i < 2; ++i) {
    vec2 bp = vec2(i == 0 ? 64.0 : 256.0, 108.0);
    vec2 d = q - bp;
    if (abs(d.x) < 4.0 && d.y >= 0.0 && d.y < 5.0) { c = vec3(0.14, 0.13, 0.17); h = 0.8; }
    float fl = vnoise(vec2(q.x * 0.5, q.y * 0.4 + u_time * 7.5) + float(i) * 5.3);
    if (abs(d.x) < 2.5 && d.y < 0.0 && d.y > -5.5 - fl * 2.0) {
      c = mix(vec3(0.32, 0.16, 0.48), vec3(0.55, 0.40, 0.72), fl);
      emit = 0.55;
    }
  }
  return vec4(c, h);
}

// 11: Guarida del Wyrm — estrato volcánico oscuro, costillar fósil y vetas de brasas
vec4 bg_guarida(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  float h = 0.0;
  float strata = sin(q.y * 0.11 + vnoise(q * 0.04) * 3.0);
  vec3 c = mix(vec3(0.05, 0.03, 0.04), vec3(0.10, 0.05, 0.05), smoothstep(-0.3, 0.6, strata));
  // grietas incandescentes en la roca basáltica (muy tenues para preservar contraste)
  float crack = vnoise(vec2(q.x * 0.09, q.y * 0.14));
  if (abs(crack - 0.5) < 0.022 && q.y > 92.0) {
    c = mix(vec3(0.45, 0.12, 0.04), vec3(0.70, 0.28, 0.06), 0.5 + 0.5 * sin(u_time * 3.2 + q.x * 0.1));
    emit = 0.45;
  }
  // costillar gigante de dragón al fondo
  vec2 rc = q - vec2(160.0, 126.0);
  if (abs(rc.x) < 76.0) {
    float rib_id = floor((rc.x + 76.0) / 18.0);
    float rx = mod(rc.x + 76.0, 18.0) - 9.0;
    float arch = -abs(rc.x) * 0.18 + 64.0;
    float rib_y = 122.0 - arch + rx * rx * 0.18;
    if (abs(q.y - rib_y) < 2.2 && q.y < 126.0) {
      c = vec3(0.17, 0.14, 0.12);
      h = 0.65;
    }
    if (mod(rib_id, 2.0) < 0.5 && abs(q.y - 104.0) < 3.0 && abs(rx) < 5.0) {
      c = vec3(0.14, 0.11, 0.10);
      h = 0.5;
    }
  }
  return vec4(c, h);
}

// 12: Santuario del Huevo — vitrales ojivales tenues, pilares de mármol y runas arcanas
vec4 bg_santuario(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  float h = 0.0;
  vec3 c = vec3(0.04, 0.05, 0.08);
  float panel = mod(q.x, 80.0);
  if (panel < 10.0 || panel > 70.0) {
    // pilastras acanaladas
    float flute = sin(panel * 1.4);
    c = mix(vec3(0.08, 0.09, 0.13), vec3(0.13, 0.15, 0.21), 0.5 + 0.5 * flute);
    h = 0.7;
  } else {
    // rosetón y vitral ojival central
    vec2 w = vec2(panel - 40.0, q.y - 68.0);
    float r = length(w);
    if (abs(w.x) < 16.0 && q.y > 40.0 && q.y < 118.0) {
      float tint = step(0.0, sin(w.x * 0.35) * cos(w.y * 0.25));
      c = mix(vec3(0.07, 0.14, 0.18), vec3(0.12, 0.10, 0.22), tint);
      if (abs(r - 12.0) < 1.4 || abs(w.x) < 1.0) {
        c = vec3(0.05, 0.06, 0.09);
        h = 0.5;
      } else {
        emit = 0.18;
      }
    }
  }
  // runas flotantes muy sutiles
  float rn = vnoise(floor(q / 6.0) * 1.37 + vec2(0.0, floor(u_time * 0.8)));
  if (rn > 0.91 && mod(q.x, 6.0) > 1.5 && mod(q.y, 6.0) > 1.5 && panel >= 12.0 && panel <= 68.0) {
    c = vec3(0.22, 0.42, 0.52);
    emit = 0.35;
  }
  return vec4(c, h);
}

// 13: Abismo Arcano — bóveda ojival de obsidiana azul-violácea, agujas lejanas, bruma, runas y ojos
vec4 bg_abismo(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  float h = 0.0;

  // 1) Capa lejana: vacío abisal con bruma violácea tenue (gradiente suave + dither sutil)
  float fog_n = vnoise(vec2(f.x * 0.032 + u_time * 0.10, f.y * 0.045 + u_time * 0.18) + s);
  float depth_t = clamp((q.y - 24.0) / 160.0, 0.0, 1.0);
  float fog_mix = clamp(0.18 + 0.45 * fog_n + 0.37 * depth_t, 0.0, 1.0);
  vec3 c = mix(vec3(0.045, 0.045, 0.10), vec3(0.085, 0.065, 0.16), q4(fog_mix));
  if (fog_mix > bayer4(q) + 0.15) c += vec3(0.012, 0.010, 0.025);

  // Siluetas de agujas de obsidiana en capa lejana f (h > 0 y borde azul-pizarra claro)
  float sp_id1 = floor(f.x / 28.0);
  float sp_h1 = hash12(vec2(sp_id1, s + 3.0));
  float sp_d1 = mod(f.x, 28.0) - 14.0;
  float sp_x1 = abs(sp_d1);
  float sp_w1 = 5.5 + sp_h1 * 4.5;
  float sp_top1 = 166.0 - (46.0 + sp_h1 * 64.0) * max(0.0, 1.0 - sp_x1 / sp_w1);
  if (f.y > sp_top1) {
    bool rim1 = (f.y < sp_top1 + 1.8) || (sp_x1 > sp_w1 - 1.4);
    c = rim1 ? vec3(0.25, 0.30, 0.45) : (sp_d1 < 0.0 ? vec3(0.10, 0.11, 0.20) : vec3(0.07, 0.08, 0.15));
    h = rim1 ? 0.50 : (sp_d1 < 0.0 ? 0.36 : 0.24);
  }

  float sp_id2 = floor((f.x + 17.0) / 42.0);
  float sp_h2 = hash12(vec2(sp_id2, s + 17.0));
  float sp_d2 = mod(f.x + 17.0, 42.0) - 21.0;
  float sp_x2 = abs(sp_d2);
  float sp_w2 = 6.5 + sp_h2 * 4.5;
  float sp_bot2 = 16.0 + (32.0 + sp_h2 * 44.0) * max(0.0, 1.0 - sp_x2 / sp_w2);
  if (f.y < sp_bot2) {
    bool rim2 = (f.y > sp_bot2 - 1.8) || (sp_x2 > sp_w2 - 1.4);
    c = rim2 ? vec3(0.27, 0.32, 0.48) : (sp_d2 < 0.0 ? vec3(0.11, 0.12, 0.21) : vec3(0.08, 0.09, 0.16));
    h = rim2 ? 0.65 : (sp_d2 < 0.0 ? 0.48 : 0.34);
  }

  // Ojos dracónicos parpadeantes en las zonas oscuras lejanas (detrás de los arcos y agujas)
  for (int i = 0; i < 3; ++i) {
    float fi = float(i);
    float jx = floor((hash12(vec2(fi, s + 7.0)) - 0.5) * 14.0);
    vec2 ep = vec2((i == 0 ? 48.0 : (i == 1 ? 128.0 : 288.0)) + jx,
                   68.0 + float((i * 2) % 3) * 14.0);
    float blink = step(0.14, fract(u_time * 0.22 + fi * 0.37));
    if (h < 0.1 && blink > 0.5 && abs(f.y - ep.y) < 0.8 &&
        (abs(f.x - (ep.x - 2.5)) < 1.1 || abs(f.x - (ep.x + 2.5)) < 1.1)) {
      c = vec3(0.72, 0.26, 0.15);
      emit = 0.56;
    }
  }

  // 2) Geometría de bóveda ojival (período 80 px, pilastras alineadas con el pozo central)
  float bay = mod(q.x - 8.0, 80.0) - 40.0;
  float ax = abs(bay);
  float px_pil = 40.0 - ax;
  float arch_y_in = 66.0 - sqrt(max(0.0, 40.0 * 40.0 - (ax + 15.0) * (ax + 15.0))) * 0.92;
  float arch_y_out = 66.0 - sqrt(max(0.0, 43.0 * 43.0 - (ax + 15.0) * (ax + 15.0))) * 0.92;
  bool in_vault = (ax < 25.0) && (q.y >= arch_y_in);
  bool in_rim = !in_vault && ((ax < 28.0 && q.y >= arch_y_out && q.y < 66.0) ||
                              (ax >= 25.0 && ax < 28.0 && q.y >= 66.0));

  if (in_vault) {
    // Haz suave de bruma abisal ascendente dentro de cada arcada
    float mist_beam = exp(-pow(ax / 16.0, 2.0));
    float mist_flow = vnoise(vec2(q.x * 0.055, q.y * 0.045 + u_time * 0.36) + s * 2.0);
    float mist_v = smoothstep(28.0, 172.0, q.y);
    float mist = mist_beam * (0.38 + 0.62 * mist_flow) * (0.20 + 0.80 * mist_v);
    if (mist * 0.72 > bayer4(q)) {
      c = mix(c, vec3(0.20, 0.26, 0.44), 0.28);
      emit = max(emit, 0.13 * mist);
    }
  } else {
    // 3) Capa cercana: sillares de obsidiana azul-violácea (bricks + bevel * 0.8)
    vec3 b = bricks(q, vec2(22.0, 11.0), s);
    float n_st = vnoise(q * 0.24 + s);
    vec3 stone = vec3(0.14, 0.12, 0.21) * (0.78 + 0.22 * q4(b.x)) * (0.88 + 0.12 * n_st);
    h = bevel(b.y) * 0.8;
    if (b.y < 1.0) {
      stone = vec3(0.07, 0.06, 0.11);
      h = 0.0;
    }

    // Pilastras monumentales, moldura de archivolt y capiteles
    if (in_rim) {
      stone = vec3(0.18, 0.17, 0.28) * (b.y < 1.0 ? 0.65 : 1.0);
      h = (b.y < 1.0) ? 0.35 : 0.92;
    } else if (ax >= 25.0 && ((q.y >= 63.0 && q.y <= 67.0) || (q.y >= 153.0 && q.y <= 159.0))) {
      stone = vec3(0.19, 0.18, 0.30);
      h = 1.0;
    } else if (px_pil <= 4.0 && q.y >= 68.0 && q.y < 153.0) {
      // Canal central de pilastra con acanalado y glifos rúnicos calados
      stone = (px_pil <= 2.5) ? vec3(0.10, 0.09, 0.16) : vec3(0.17, 0.15, 0.26);
      h = (px_pil <= 2.5) ? 0.45 : 0.88;
      float ry_f = mod(q.y - 74.0, 26.0);
      if (px_pil <= 2.5 && q.y >= 74.0 && q.y < 148.0 && ry_f < 7.0) {
        int rx = int(floor(px_pil + 0.5));
        int ry = int(floor(ry_f));
        int tier = int(floor((q.y - 74.0) / 26.0));
        int pid = int(floor((q.x + 32.0) / 80.0));
        int glyph_id = (tier + pid) % 3;
        bool rune_px = false;
        if (glyph_id == 0) {
          rune_px = (rx == 0 && ry >= 0 && ry <= 6) || (rx == 1 && (ry == 1 || ry == 5)) || (rx == 2 && ry == 3);
        } else if (glyph_id == 1) {
          rune_px = (rx == 2 && ry >= 1 && ry <= 5) || (rx == abs(ry - 3) && ry >= 1 && ry <= 5);
        } else {
          rune_px = (rx == 0 && ry >= 0 && ry <= 6) || (rx == ry && ry <= 2) || (rx == 2 && ry == 5);
        }
        if (rune_px) {
          float rp = 0.5 + 0.5 * sin(u_time * 2.2 + float(tier) * 1.7 + float(pid) * 2.3);
          stone = mix(vec3(0.28, 0.68, 0.88), vec3(0.56, 0.40, 0.92), 0.35);
          h = 0.96;
          emit = 0.30 + 0.20 * rp;
        }
      }
    }

    // Cristales laterales oblicuos en los hombros y basas de las pilastras
    bool cr_top = (px_pil >= 7.0 && px_pil <= 11.0 && q.y >= 57.0 && q.y <= 62.0);
    bool cr_bot = (px_pil >= 7.0 && px_pil <= 11.0 && q.y >= 148.0 && q.y <= 152.0);
    if (cr_top || cr_bot) {
      float cy = cr_top ? (62.0 - q.y) : (152.0 - q.y);
      float tilt_x = (px_pil - 7.0) - cy * 0.45;
      if (abs(tilt_x - 1.2) <= 0.85 && cy <= 4.5) {
        float cp = 0.5 + 0.5 * sin(u_time * 2.6 + floor((q.x + 32.0) / 80.0) * 1.9);
        bool tip = (cy >= 3.0);
        stone = tip ? vec3(0.42, 0.82, 0.94) : vec3(0.54, 0.34, 0.86);
        h = 1.0;
        emit = tip ? (0.40 + 0.16 * cp) : 0.29;
      }
    }
    c = stone;
  }

  // 4) Esporas violáceas-cian flotando en la bóveda
  float m_cyan = motes(q, 24.0, vec2(2.0, -8.5), s + 5.0, 0.20);
  if (m_cyan > 0.0) {
    c = vec3(0.44, 0.86, 0.95);
    emit = clamp(0.32 + 0.22 * m_cyan, 0.28, 0.65);
  }
  float m_viol = motes(q, 20.0, vec2(-2.5, -6.0), s + 13.0, 0.22);
  if (m_viol > 0.0) {
    c = vec3(0.66, 0.42, 0.94);
    emit = clamp(0.29 + 0.20 * m_viol, 0.28, 0.65);
  }

  return vec4(c, h);
}

// 14: Archivo Sumergido — bloques húmedos, caños, marcas de agua, burbujas y verdín
vec4 bg_aqueduct(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  vec3 b = bricks(q, vec2(24.0, 12.0), s);
  float n = vnoise(q * 0.10 + s);
  vec3 c = vec3(0.06, 0.15, 0.18) * (0.75 + 0.25 * q4(b.x)) * (0.85 + 0.15 * n);
  float h = bevel(b.y);
  if (b.y < 1.0) c = vec3(0.02, 0.05, 0.07);
  // marcas del nivel del agua (sumergido) y verdín por debajo
  if (q.y > 132.0) c = mix(c, vec3(0.03, 0.10, 0.12), 0.5);
  if (abs(q.y - 132.0) < 1.0 || abs(q.y - 96.0) < 0.6) c = vec3(0.10, 0.24, 0.25);
  // caño horizontal con bridas y bajada vertical
  float px = 84.0 + mod(s * 47.0, 152.0);
  float hp = pipe_h(abs(q.y - 52.0), 5.0);
  if (hp >= 0.0) {
    bool fl = mod(q.x + 8.0, 64.0) < 4.0;
    c = vec3(0.15, 0.20, 0.22) * (0.6 + 0.4 * hp) * (fl ? 1.25 : 1.0); h = hp;
  }
  float hv = pipe_h(abs(q.x - px), 4.0);
  if (hv >= 0.0 && q.y < 52.0) { c = vec3(0.14, 0.19, 0.21) * (0.6 + 0.4 * hv); h = hv; }
  // burbujas que suben (brillo cian, luz propia)
  float bub = motes(q, 18.0, vec2(1.0, -26.0), s + 2.0, 0.30);
  if (bub > 0.0) { c = vec3(0.70, 0.95, 1.0); emit = 0.8 * bub; }
  return vec4(c, h);
}

// 15: Torre de los Ecos — sillares altos, vitrales ojivales, campanas y polvo que cae
vec4 bg_tower(vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  vec3 b = bricks(q, vec2(16.0, 8.0), s);
  float n = vnoise(q * 0.12 + s);
  vec3 c = vec3(0.10, 0.11, 0.16) * (0.75 + 0.25 * q4(b.x)) * (0.9 + 0.1 * n);
  float h = bevel(b.y);
  if (b.y < 1.0) c = vec3(0.03, 0.03, 0.06);
  // vitrales ojivales altos cada 80 px
  float bay = mod(q.x - 8.0, 80.0) - 40.0;
  float ax = abs(bay);
  if (ax < 16.0 && q.y > 30.0 && q.y < 96.0) {
    float tint = step(0.0, sin(ax * 0.45) * cos(q.y * 0.16));
    c = mix(vec3(0.08, 0.10, 0.20), vec3(0.16, 0.14, 0.30), tint);
    h = 0.4;
    emit = 0.16;
    if (abs(ax) < 1.2 || (q.y > 84.0 && q.y < 90.0)) { c = vec3(0.05, 0.06, 0.10); h = 0.5; emit = 0.0; }
  }
  // campanas colgando en la parte alta
  float k = floor((q.x + 20.0) / 40.0);
  float hk = hash12(vec2(k, s + 4.0));
  float bx = k * 40.0 + 10.0 + floor(hk * 20.0);
  if (q.x >= bx - 4.0 && q.x <= bx + 4.0 && q.y >= 24.0 && q.y <= 34.0) {
    float dy = q.y - 24.0;
    float wdt = 2.0 + dy * 0.5;
    if (abs(q.x - bx) < wdt) {
      c = vec3(0.34, 0.30, 0.22) * (0.8 + 0.2 * hk); h = 1.0;
      if (abs(q.x - bx) < 0.6 && q.y >= 32.0) c = vec3(0.55, 0.50, 0.38);
    }
  }
  // eco: motas de polvo que caen lento (luz propia tenue)
  float p = motes(q, 20.0, vec2(0.0, 6.0), s + 3.0, 0.22);
  if (p > 0.0) { c = vec3(0.82, 0.86, 0.98); emit = 0.6 * p; }
  return vec4(c, h);
}

// 16: Superficie abierta (Acto III) — cielo, nubes, antiguos castillos rotos por dragones,
// colinas arboladas y fauna en segundo plano (elefantes y panteras) con parallax multicapa real.
float sd_seg(vec2 p, vec2 a, vec2 b, out float t_out) {
  vec2 pa = p - a, ba = b - a;
  float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-4), 0.0, 1.0);
  t_out = h;
  return length(pa - ba * h);
}

bool in_tri(vec2 p, vec2 a, vec2 b, vec2 c) {
  vec2 v0 = c - a, v1 = b - a, v2 = p - a;
  float d00 = dot(v0, v0), d01 = dot(v0, v1), d02 = dot(v0, v2);
  float d11 = dot(v1, v1), d12 = dot(v1, v2);
  float inv = 1.0 / max(d00 * d11 - d01 * d01, 1e-4);
  float u = (d11 * d02 - d01 * d12) * inv;
  float v = (d00 * d12 - d01 * d02) * inv;
  return u >= 0.0 && v >= 0.0 && (u + v) <= 1.0;
}

vec4 bg_superficie(vec2 screen_p, vec2 cam, float s, out float emit) {
  emit = 0.0;
  float sy = screen_p.y;  // 0 arriba .. 180 abajo
  float sky_t = clamp(sy / 140.0, 0.0, 1.0);
  float d = bayer4(screen_p);
  float band = floor(sky_t * 5.0 + d * 0.85) / 5.0;
  vec3 sky_top = vec3(0.18, 0.34, 0.56);
  vec3 sky_mid = vec3(0.42, 0.58, 0.76);
  vec3 sky_hor = vec3(0.84, 0.66, 0.46);
  vec3 col = mix(mix(sky_top, sky_mid, smoothstep(0.0, 0.55, band)), sky_hor, smoothstep(0.45, 1.0, band));
  float h = 0.05;

  // Sol distante con halo suave (parallax muy lento 0.04x)
  vec2 sun_p = vec2(mod(240.0 - cam.x * 0.04, 380.0) - 30.0, 34.0);
  float sun_d = length(screen_p - sun_p);
  if (sun_d < 13.0) {
    col = vec3(0.98, 0.90, 0.62);
    emit = 0.35;
  } else if (sun_d < 26.0) {
    col = mix(col, vec3(0.94, 0.78, 0.52), 0.35 * (1.0 - (sun_d - 13.0) / 13.0));
  }

  // Capa 0: nubes lentas (parallax 0.09x + deriva temporal)
  vec2 cl_p = vec2(screen_p.x + cam.x * 0.09 + u_time * 3.5, sy);
  if (sy > 10.0 && sy < 68.0) {
    float cn = vnoise(vec2(cl_p.x * 0.035, sy * 0.09 + s * 0.1));
    if (cn > 0.66) {
      col = mix(col, vec3(0.94, 0.88, 0.80), cn > 0.75 ? 0.75 : 0.42);
      h = 0.10;
    }
  }

  // Capa 1: Antiguos castillos rotos por dragones (parallax 0.22x de u_cam.x)
  float cx = screen_p.x + cam.x * 0.22;
  float cid = floor(cx / 180.0);
  float lx = mod(cx, 180.0);
  float chash = hash12(vec2(cid, 17.0));
  // Muralla base rota con boquete central de fuego de dragón
  float wall_top = 104.0 + floor(chash * 14.0);
  float breach = exp(-pow((lx - 90.0) / 22.0, 2.0)) * 22.0;
  float wall_y = wall_top + breach + floor(vnoise(vec2(lx * 0.18, cid)) * 6.0);
  // Torre izquierda partida en diagonal (zarpazo de dragón)
  bool in_t1 = (lx >= 24.0 && lx <= 50.0 && sy >= (64.0 + max(0.0, (lx - 32.0) * 0.85)));
  // Torre derecha derrumbada con almenas rotas
  float crenel = mod(floor(lx / 4.0), 2.0) * 4.0;
  bool in_t2 = (lx >= 122.0 && lx <= 152.0 && sy >= (74.0 + crenel + max(0.0, (134.0 - lx) * 0.75)));
  // Aguja central quebrada
  bool in_t3 = (lx >= 70.0 && lx <= 82.0 && sy >= 78.0 + abs(lx - 76.0) * 1.4);
  bool in_castle = (sy >= wall_y) || in_t1 || in_t2 || in_t3;
  // Ventanales / grietas de piedra y humo de dragón saliendo de las torres rotas
  if (in_castle && sy < 156.0) {
    vec3 br = bricks(vec2(cx, sy), vec2(8.0, 5.0), cid + 3.0);
    col = mix(vec3(0.24, 0.23, 0.30), vec3(0.34, 0.31, 0.38), br.x * 0.6 + (br.y > 0.5 ? 0.25 : 0.0));
    h = 0.28;
    // Arco roto / ventana sombría
    if ((lx > 34.0 && lx < 41.0 && sy > 86.0 && sy < 100.0) ||
        (lx > 134.0 && lx < 141.0 && sy > 90.0 && sy < 104.0)) {
      col = vec3(0.13, 0.13, 0.19);
    }
    // Brasas tenues en el boquete de dragón
    if (abs(lx - 90.0) < 16.0 && abs(sy - wall_y) < 3.0 && hash12(vec2(floor(lx), floor(sy))) > 0.72) {
      col = vec3(0.92, 0.42, 0.16);
      emit = 0.45;
    }
  } else if (sy < wall_top + 10.0 && sy > 24.0) {
    // Humo tenue elevándose desde la torre rota izquierda
    float sx_drift = lx - 38.0 - sin(u_time * 0.7 + sy * 0.08 + cid) * 5.0 - (wall_top - sy) * 0.15;
    if (abs(sx_drift) < 7.0 + (wall_top - sy) * 0.12 && vnoise(vec2(lx * 0.14, sy * 0.12 + u_time * 1.4)) > 0.58) {
      col = mix(col, vec3(0.40, 0.38, 0.42), 0.32);
    }
  }

  // Escena legendaria animada arriba del castillo central (duel_cx = 758, torre izq de cid=4, claro cx=8..9):
  // Dos dragones (carmesí arriba-izq y azul zafiro abajo-der) sobre un arco de piedra en duelo de fuego.
  // Se evalúa en coordenada continua `cx` (sin cortes en los bordes de 180 px).
  if (abs(cx - 758.0) <= 68.0 && sy < 134.0) {
    vec2 p = vec2(cx - 758.0, sy - 48.0);
    // Estrellas suaves titilando en el cielo nocturno alrededor del duelo
    if (sy < 72.0) {
      vec2 sc = floor(vec2(cx, sy) / 2.0);
      float sh = hash12(sc + vec2(41.0, 19.0));
      if (sh > 0.987) {
        float tw = 0.45 + 0.55 * sin(u_time * (2.5 + fract(sh * 37.0) * 3.0) + sh * 90.0);
        float mask = 1.0 - smoothstep(48.0, 68.0, abs(p.x));
        col = mix(col, vec3(0.88, 0.95, 1.0), tw * 0.78 * mask);
        emit = max(emit, tw * 0.35 * mask);
      }
    }
    if (abs(p.x) <= 60.0 && p.y >= -42.0 && p.y <= 84.0) {
      float breath = 0.74 + 0.26 * sin(u_time * 2.4);
      float fl_r = sin(u_time * 2.2) * 3.2;
      float fl_b = sin(u_time * 2.2 + 1.55) * 3.2;
      float t0 = 0.0;
      vec2 m_red = vec2(5.5, -10.0);
      vec2 m_blu = vec2(21.5, 1.5);
      vec2 glow_c = mix(m_red, m_blu, 0.45);
      // Halo luminoso celeste-dorado suave (sin corte de caja)
      float gdist = length(p - glow_c);
      float edge_fade = 1.0 - smoothstep(38.0, 58.0, abs(p.x));
      float halo = exp(-gdist / 16.0) * (0.45 * breath) * edge_fade;
      col = mix(col, vec3(0.58, 0.84, 0.98), halo * 0.68);
      col += vec3(0.38, 0.28, 0.10) * exp(-gdist / 9.5) * breath * edge_fade;
      emit = max(emit, exp(-gdist / 11.0) * 0.34 * breath * edge_fade);

      // 1) Pináculo / arco de piedra con hueco central naciendo de la torre del castillo
      bool in_arch = (p.y >= -6.0 && p.y <= 82.0) &&
                     (p.x >= -10.5 - max(0.0, p.y - 16.0) * 0.10) &&
                     (p.x <= 7.5 + max(0.0, p.y - 14.0) * 0.12);
      // Contorno rocoso irregular arriba
      if (p.y < -2.0 && (p.x < -8.0 || p.x > 5.0)) in_arch = false;
      if (p.y < -5.0 && abs(p.x + 1.5) > 5.5) in_arch = false;
      // Ventana / hueco ovalado en el centro del arco de roca
      vec2 hole = vec2((p.x + 1.0) / 3.6, (p.y - 11.5) / 7.2);
      if (dot(hole, hole) < 1.0) in_arch = false;
      if (in_arch) {
        float rn = vnoise(vec2(p.x * 0.35, p.y * 0.30 + 7.0));
        vec3 rock = mix(vec3(0.18, 0.21, 0.30), vec3(0.32, 0.36, 0.46), rn);
        float rim = exp(-length(p - glow_c) / 18.0) * breath;
        rock += vec3(0.36, 0.28, 0.16) * rim * (p.x > 1.0 || p.y < -1.0 ? 1.0 : 0.35);
        col = rock;
        h = 0.36;
      }

      // 2) Dragón superior izquierdo (carmesí / púrpura-borravino) posado sobre el arco
      int rpart = 0;  // 1=ala tras, 2=ala del mem, 3=cuerpo/hueso, 4=brillo fuego, 5=ojo
      vec2 rbw0 = vec2(-8.0, -18.0), rbw1 = vec2(6.0, -25.0 + fl_r * 0.5), rbw2 = vec2(-14.0, -24.0 + fl_r * 0.4);
      if (in_tri(p, rbw0, rbw1, rbw2)) rpart = 1;
      vec2 rw_sh = vec2(-10.0, -14.0);
      vec2 rw_el = vec2(-22.0, -33.0 + fl_r);
      vec2 rw_t1 = vec2(-42.0, -33.0 + fl_r * 1.1);
      vec2 rw_t2 = vec2(-46.0, -18.0 + fl_r * 0.8);
      vec2 rw_t3 = vec2(-36.0, -6.0 + fl_r * 0.5);
      vec2 rw_t4 = vec2(-22.0, -8.0 + fl_r * 0.3);
      bool rmem = in_tri(p, rw_sh, rw_el, rw_t1) || in_tri(p, rw_el, rw_t1, rw_t2) ||
                  in_tri(p, rw_el, rw_t2, rw_t3) || in_tri(p, rw_el, rw_t3, rw_t4) ||
                  in_tri(p, rw_sh, rw_el, rw_t4);
      if (length(p - mix(rw_t1, rw_t2, 0.5) - vec2(-2.0, 0.5)) < 5.2 ||
          length(p - mix(rw_t2, rw_t3, 0.5) - vec2(-2.0, 1.8)) < 5.5 ||
          length(p - mix(rw_t3, rw_t4, 0.5) - vec2(0.0, 2.5)) < 4.8) rmem = false;
      if (rmem) rpart = 2;
      if (sd_seg(p, rw_sh, rw_el, t0) < 1.5 || sd_seg(p, rw_el, rw_t1, t0) < 0.9 ||
          sd_seg(p, rw_el, rw_t2, t0) < 0.85 || sd_seg(p, rw_el, rw_t3, t0) < 0.8) rpart = 3;
      float rtw = sin(u_time * 2.5) * 1.2;
      if (sd_seg(p, vec2(-11.0, -7.0), vec2(-27.0, -2.5), t0) < mix(2.2, 1.3, t0) ||
          sd_seg(p, vec2(-27.0, -2.5), vec2(-32.0, 2.5), t0) < 1.2 ||
          sd_seg(p, vec2(-32.0, 2.5), vec2(-18.0, 6.5 + rtw), t0) < mix(1.1, 0.65, t0)) rpart = 3;
      if (sd_seg(p, vec2(-11.0, -14.0), vec2(-8.0, -6.5), t0) < mix(3.4, 2.6, t0) ||
          sd_seg(p, vec2(-8.0, -7.0), vec2(-4.5, -5.0), t0) < 1.6 ||
          sd_seg(p, vec2(-10.0, -15.0), vec2(-1.0, -16.5), t0) < mix(2.4, 1.8, t0) ||
          sd_seg(p, vec2(-1.0, -16.5), vec2(5.5, -10.5), t0) < mix(1.9, 1.5, t0)) rpart = 3;
      if (sd_seg(p, vec2(4.0, -11.5), vec2(8.0, -9.5), t0) < 1.6) rpart = 4;
      if (length(p - vec2(6.0, -11.2)) < 0.85) rpart = 5;
      if (rpart > 0) {
        float tex = vnoise(vec2(p.x * 0.4, p.y * 0.4 + 2.0));
        if (rpart == 1) col = mix(vec3(0.48, 0.14, 0.36), vec3(0.66, 0.24, 0.46), tex);
        else if (rpart == 2) col = mix(vec3(0.26, 0.10, 0.22), vec3(0.40, 0.15, 0.30), tex);
        else if (rpart == 3) {
          col = mix(vec3(0.24, 0.09, 0.13), vec3(0.46, 0.17, 0.15), tex);
          col += vec3(0.50, 0.26, 0.08) * exp(-length(p - m_red) / 11.0) * breath;
        } else if (rpart == 4) { col = vec3(0.95, 0.60, 0.20); emit = max(emit, 0.60 * breath); }
        else { col = vec3(1.0, 0.94, 0.48); emit = max(emit, 0.80); }
        h = 0.44;
      }

      // 3) Dragón inferior derecho (azul zafiro / cobalto) aferrado al costado derecho del arco
      int bpart = 0;  // 1=ala mem azul, 2=cuerpo/cola/hueso, 3=brillo fuego, 4=ojo
      vec2 bw_sh = vec2(14.0, 12.0);
      vec2 bw_el = vec2(32.0, 7.0 + fl_b);
      vec2 bw_t1 = vec2(46.0, 21.0 + fl_b);
      vec2 bw_t2 = vec2(38.0, 34.0 + fl_b * 0.8);
      vec2 bw_t3 = vec2(25.0, 31.0 + fl_b * 0.6);
      vec2 bw_t4 = vec2(16.0, 27.0 + fl_b * 0.4);
      bool bmem = in_tri(p, bw_sh, bw_el, bw_t1) || in_tri(p, bw_el, bw_t1, bw_t2) ||
                  in_tri(p, bw_el, bw_t2, bw_t3) || in_tri(p, bw_el, bw_t3, bw_t4) ||
                  in_tri(p, bw_sh, bw_el, bw_t4);
      if (length(p - mix(bw_t1, bw_t2, 0.5) - vec2(1.8, 1.8)) < 5.0 ||
          length(p - mix(bw_t2, bw_t3, 0.5) - vec2(0.0, 2.5)) < 5.0 ||
          length(p - mix(bw_t3, bw_t4, 0.5) - vec2(-1.0, 2.5)) < 4.5) bmem = false;
      if (bmem) bpart = 1;
      if (sd_seg(p, bw_sh, bw_el, t0) < 1.5 || sd_seg(p, bw_el, bw_t1, t0) < 0.9 ||
          sd_seg(p, bw_el, bw_t2, t0) < 0.85 || sd_seg(p, bw_el, bw_t3, t0) < 0.8) bpart = 2;
      float btw = sin(u_time * 2.5 + 1.3) * 1.2;
      if (sd_seg(p, vec2(10.0, 16.0), vec2(-2.0, 22.0), t0) < mix(2.2, 1.4, t0) ||
          sd_seg(p, vec2(-2.0, 22.0), vec2(-15.0, 19.5 + btw), t0) < mix(1.4, 1.0, t0) ||
          sd_seg(p, vec2(-15.0, 19.5 + btw), vec2(-12.0, 13.5 + btw), t0) < mix(1.0, 0.65, t0)) bpart = 2;
      if (sd_seg(p, vec2(10.0, 15.0), vec2(14.0, 8.0), t0) < mix(3.0, 2.6, t0) ||
          sd_seg(p, vec2(12.0, 9.0), vec2(4.0, 2.5), t0) < 1.5 ||
          sd_seg(p, vec2(11.0, 14.0), vec2(5.5, 16.0), t0) < 1.5 ||
          sd_seg(p, vec2(14.0, 8.5), vec2(23.5, 8.0), t0) < mix(2.2, 1.6, t0) ||
          sd_seg(p, vec2(23.5, 8.0), vec2(24.0, 2.0), t0) < mix(1.7, 1.4, t0)) bpart = 2;
      if (sd_seg(p, vec2(24.0, 2.0), vec2(20.5, 1.0), t0) < 1.6) bpart = 3;
      if (length(p - vec2(22.2, 1.2)) < 0.85) bpart = 4;
      if (bpart > 0) {
        float tex = vnoise(vec2(p.x * 0.4, p.y * 0.4 + 11.0));
        if (bpart == 1) col = mix(vec3(0.08, 0.16, 0.34), vec3(0.18, 0.30, 0.54), tex);
        else if (bpart == 2) {
          col = mix(vec3(0.12, 0.22, 0.40), vec3(0.28, 0.44, 0.66), tex);
          col += vec3(0.42, 0.36, 0.18) * exp(-length(p - m_blu) / 11.0) * breath;
        } else if (bpart == 3) { col = vec3(0.94, 0.84, 0.42); emit = max(emit, 0.60 * breath); }
        else { col = vec3(1.0, 0.96, 0.68); emit = max(emit, 0.80); }
        h = 0.45;
      }

      // 4) Llamarada serpenteante con chispas animadas entre las dos bocas
      vec2 fdir = m_blu - m_red;
      float flen = length(fdir);
      vec2 fnrm = vec2(-fdir.y, fdir.x) / max(flen, 1e-4);
      float ft = clamp(dot(p - m_red, fdir) / max(flen * flen, 1e-4), 0.0, 1.0);
      float bend = (sin(ft * 14.0 - u_time * 16.0) * 1.4 + sin(ft * 26.0 + u_time * 11.0) * 0.7) * sin(ft * 3.14159);
      vec2 fpt = mix(m_red, m_blu, ft) + fnrm * bend;
      float fdist = length(p - fpt);
      float fnoise = vnoise(vec2(ft * 12.0 - u_time * 9.0, p.y * 0.5));
      float fthick = (1.1 + 0.9 * sin(ft * 3.14159) + fnoise * 0.7) * breath;
      if (fdist < fthick + 1.2) {
        float core = 1.0 - smoothstep(0.0, fthick * 0.65, fdist);
        float outer = 1.0 - smoothstep(fthick * 0.45, fthick + 1.2, fdist);
        vec3 fcol = mix(vec3(1.0, 0.50, 0.10), vec3(1.0, 0.98, 0.78), core);
        col = mix(col, fcol, max(core, outer * 0.88));
        emit = max(emit, max(core * 0.96, outer * 0.72) * breath);
        h = 0.52;
      }
    }
  }

  // Capa 2: Colinas y arboleda lejana (parallax 0.42x de u_cam.x)
  float hx = screen_p.x + cam.x * 0.42;
  float hill_y = 128.0 + sin(hx * 0.018) * 10.0 + sin(hx * 0.047 + 1.3) * 5.0;
  float tree_ridge = hill_y - 6.0 - floor(vnoise(vec2(floor(hx / 6.0), 9.0)) * 9.0);
  if (sy >= tree_ridge) {
    col = (sy < hill_y) ? vec3(0.14, 0.28, 0.20) : vec3(0.18, 0.34, 0.20);
    if (sy > hill_y + 12.0) col = vec3(0.12, 0.24, 0.15);
    h = 0.42;
  }

  // Capa 3: Fauna lejana sobria en segundo plano:
  // - Pocos Dragones majestuosos en vuelo planeado (cada 680 px, parallax 0.30x)
  // - Pocos Elefantes caminando lento por la pradera (cada 560 px, solo cerca del suelo)
  float dx_bg = screen_p.x + cam.x * 0.30;
  float dr_scroll = dx_bg - u_time * 13.0 + 180.0;
  float dr_id = floor(dr_scroll / 680.0);
  float dr_x = mod(dr_scroll, 680.0);
  float dr_y = 46.0 + sin(u_time * 1.0 + dr_id * 2.1) * 6.0;
  vec2 dp = vec2(dr_x - 340.0, sy - dr_y);
  if (abs(dp.x) <= 34.0 && abs(dp.y) <= 28.0) {
    float flap = sin(u_time * 2.8 + dr_id * 1.7);
    float t0 = 0.0;
    int part = 0;  // 0=nada, 1=membrana trasera, 2=cuerpo/cola/hueso, 3=membrana delantera, 4=brillo lomo/hueso, 5=ojo

    // 1) Ala trasera arqueada arriba-derecha (con festones inferiores)
    vec2 bw0 = vec2(2.0, -5.0);
    vec2 bw1 = vec2(14.0, -15.0 + flap * 2.5);
    vec2 bw2 = vec2(26.0, -4.0 + flap * 4.0);
    vec2 bw3 = vec2(17.0, 2.0 + flap * 2.0);
    vec2 bw4 = vec2(8.0, -2.0 + flap * 1.0);
    bool bmem = in_tri(dp, bw0, bw1, bw2) || in_tri(dp, bw0, bw2, bw3) || in_tri(dp, bw0, bw3, bw4);
    // Recortes festoneados en el borde inferior del ala trasera
    if (length(dp - vec2(22.0, 2.5 + flap * 3.0)) < 5.2 ||
        length(dp - vec2(12.5, 2.0 + flap * 1.5)) < 4.5) bmem = false;
    if (bmem) part = 1;
    if (sd_seg(dp, bw0, bw1, t0) < 1.5 || sd_seg(dp, bw1, bw2, t0) < 1.2 ||
        sd_seg(dp, bw1, bw3, t0) < 0.9) part = 2;

    // 2) Cola larga y ondulante hacia atrás-izquierda con púas dorsales
    float tail_w = sin(u_time * 3.2 + dp.x * 0.22 + dr_id) * 1.3;
    vec2 ta = vec2(-4.0, -5.5), tb = vec2(-18.0, -7.5 + tail_w * 0.5), tc = vec2(-31.0, -6.0 + tail_w);
    float dt1 = sd_seg(dp, ta, tb, t0);
    if (dt1 < mix(2.4, 1.3, t0)) part = (dp.y < mix(ta.y, tb.y, t0) - 0.8) ? 4 : 2;
    float dt2 = sd_seg(dp, tb, tc, t0);
    if (dt2 < mix(1.3, 0.65, t0)) part = 2;
    // Púas dorsales sobre la espalda y cola
    if (dp.x > -22.0 && dp.x < 5.0 && mod(floor(dp.x), 2.0) < 0.5) {
      float spine_y = (dp.x > -4.0) ? mix(-6.5, -5.5, (dp.x + 4.0) / 9.0)
                                    : mix(-8.5 + tail_w * 0.4, -6.8, (dp.x + 22.0) / 18.0);
      if (dp.y >= spine_y - 2.2 && dp.y <= spine_y) part = 4;
    }

    // 3) Pata trasera recogida con garras
    if (sd_seg(dp, vec2(-4.0, -4.0), vec2(-7.5, 0.5), t0) < 1.9 ||
        sd_seg(dp, vec2(-7.5, 0.5), vec2(-13.5, -0.5), t0) < 1.1 ||
        sd_seg(dp, vec2(-13.5, -0.5), vec2(-16.0, 1.0), t0) < 0.7) part = 2;

    // 4) Torso, cuello largo arqueado y cabeza afilada con cuernos (mirando abajo-derecha)
    if (sd_seg(dp, vec2(-4.0, -5.0), vec2(5.5, -3.0), t0) < mix(3.2, 3.6, t0))
      part = (dp.y < -5.8) ? 4 : 2;
    vec2 n0 = vec2(5.0, -3.5), n1 = vec2(14.5, 0.5), n2 = vec2(20.5, 8.0), n3 = vec2(23.5, 11.5);
    if (sd_seg(dp, n0, n1, t0) < mix(2.6, 1.9, t0)) part = (dp.y < mix(n0.y, n1.y, t0) - 0.8) ? 4 : 2;
    if (sd_seg(dp, n1, n2, t0) < mix(1.9, 1.6, t0)) part = 2;
    if (sd_seg(dp, n2, n3, t0) < mix(1.9, 0.9, t0)) part = 2;
    // Cuernos hacia atrás desde la nuca
    if (sd_seg(dp, vec2(19.5, 6.0), vec2(16.0, 2.0), t0) < 0.85 ||
        sd_seg(dp, vec2(20.5, 7.0), vec2(18.5, 3.0), t0) < 0.80) part = 4;
    // Ojo sutil
    if (length(dp - vec2(21.5, 8.8)) < 0.9) part = 5;

    // 5) Ala delantera GIGANTE desplegada abajo-izquierda con 4 costillas y arcos festoneados
    vec2 w_sh = vec2(1.0, -2.5);
    vec2 w_el = vec2(11.5, 8.5 + flap * 2.5);
    vec2 w_claw = vec2(13.5, 14.5 + flap * 3.0);
    vec2 w_t1 = vec2(-22.5, 5.5 - flap * 4.0);
    vec2 w_t2 = vec2(-21.0, 17.5 - flap * 3.0);
    vec2 w_t3 = vec2(-7.5, 22.5 - flap * 2.0);
    vec2 w_t4 = vec2(6.5, 17.5 - flap * 1.0);
    bool fmem = in_tri(dp, w_sh, w_el, w_t1) || in_tri(dp, w_el, w_t1, w_t2) ||
                in_tri(dp, w_el, w_t2, w_t3) || in_tri(dp, w_el, w_t3, w_t4) ||
                in_tri(dp, w_sh, w_el, w_t4);
    // 3 arcos festoneados cóncavos en el borde de la membrana (forma de murciélago/dragón)
    if (length(dp - mix(w_t1, w_t2, 0.5) - vec2(-2.2, 0.0)) < 5.6 ||
        length(dp - mix(w_t2, w_t3, 0.5) - vec2(-1.5, 2.2)) < 6.4 ||
        length(dp - mix(w_t3, w_t4, 0.5) - vec2(0.8, 3.2)) < 6.2) fmem = false;
    if (fmem) part = 3;
    // Borde óseo principal + espolón/garra del codo + 4 costillas radiales
    if (sd_seg(dp, w_sh, w_el, t0) < 1.8 || sd_seg(dp, w_el, w_claw, t0) < 0.95) part = 4;
    if (sd_seg(dp, w_el, w_t1, t0) < 1.0 || sd_seg(dp, w_el, w_t2, t0) < 0.95 ||
        sd_seg(dp, w_el, w_t3, t0) < 0.90 || sd_seg(dp, w_el, w_t4, t0) < 0.85) part = 2;

    if (part > 0) {
      float tex = vnoise(vec2(dp.x * 0.45, dp.y * 0.45 + dr_id));
      if (part == 1) col = mix(vec3(0.20, 0.11, 0.16), vec3(0.28, 0.16, 0.21), tex);
      else if (part == 2) col = mix(vec3(0.13, 0.11, 0.16), vec3(0.21, 0.18, 0.23), tex);
      else if (part == 3) col = mix(vec3(0.24, 0.15, 0.21), vec3(0.34, 0.23, 0.28), tex);
      else if (part == 4) col = vec3(0.40, 0.34, 0.38);
      else { col = vec3(0.98, 0.62, 0.22); emit = 0.45; }
      h = (part == 3 || part == 4) ? 0.42 : 0.34;
    }
  }

  if (cam.y > 540.0) {
    float fx = screen_p.x + cam.x * 0.55;
    // Elefante lejano caminando lento hacia la derecha cada 560 px (pocos, solo en la pradera)
    float el_x = mod(fx - u_time * 8.0, 560.0);
    float el_y = 148.0;
    vec2 ep = vec2(el_x - 280.0, sy - el_y);
    bool el_body = (abs(ep.x) < 11.0 && ep.y > -12.0 && ep.y < -2.0);
    bool el_head = (ep.x >= 9.0 && ep.x < 16.0 && ep.y > -11.0 && ep.y < -3.0);
    bool el_trunk = (ep.x >= 15.0 && ep.x < 19.0 && ep.y > -8.0 && ep.y < 1.0);
    bool el_tusk = (ep.x >= 13.0 && ep.x < 18.0 && ep.y >= -4.0 && ep.y <= -2.0);
    float leg_sw = floor(sin(u_time * 3.5) * 2.0);
    bool el_legs = (ep.y >= -2.0 && ep.y < 6.0) &&
                   ((abs(ep.x + 7.0 - leg_sw) < 2.2) || (abs(ep.x - 5.0 + leg_sw) < 2.2));
    if (el_body || el_head || el_trunk || el_legs) {
      col = el_tusk ? vec3(0.92, 0.90, 0.80) : vec3(0.26, 0.30, 0.34);
      h = 0.55;
    }
  }

  return vec4(col, h);
}

vec4 bg_theme_px(int theme, vec2 q, vec2 f, float s, out float emit) {
  emit = 0.0;
  if (theme == 1) return bg_pozo(q, f, s, emit);
  if (theme == 2) return bg_raices(q, f, s, emit);
  if (theme == 3) return bg_grieta(q, f, s, emit);
  if (theme == 4) return bg_cisterna(q, f, s, emit);
  if (theme == 5) return bg_nido(q, f, s, emit);
  if (theme == 6) return bg_engranajes(q, f, s, emit);
  if (theme == 7) return bg_invertido(q, f, s, emit);
  if (theme == 8) return bg_arena(q, f, s, emit);
  if (theme == 9) return vec4(0.05, 0.06, 0.10, 0.0);  // vacio: el fondo liso de antes
  if (theme == 10) return bg_cripta(q, f, s, emit);
  if (theme == 11) return bg_guarida(q, f, s, emit);
  if (theme == 12) return bg_santuario(q, f, s, emit);
  if (theme == 13) return bg_abismo(q, f, s, emit);
  if (theme == 14) return bg_aqueduct(q, f, s, emit);
  if (theme == 15) return bg_tower(q, f, s, emit);
  if (theme == 16) return bg_superficie(q, u_cam, s, emit);
  return bg_cueva(q, f, s, emit);
}

// Fondo en px de mundo: elige tema por chunk, calcula normal por diferencias de altura.
// lr (respuesta a la luz) = 0 → el light pass lo trata como fondo (menos luz del player).
vec3 backdrop(vec2 world, vec2 local, out vec3 n, out float emit, out float lr) {
  vec2 csz = vec2(320.0, 184.0);
  ivec2 c = clamp(ivec2(floor(local / csz)), ivec2(0), ivec2(2));
  int idx = c.y * 3 + c.x;
  int theme = u_bg_theme[idx];
  float s = float(u_bg_seed[idx] % 997) + 1.0;
  vec2 corg = u_chunk + vec2(c) * csz;   // origen del chunk en px de mundo
  vec2 q = floor(world - corg);
  vec2 f = floor(q + (u_cam - corg) * 0.35);  // capa lejana: se mueve más lento que el mundo
  vec2 q_bg = (theme == 16) ? floor(world - u_cam) : q;
  float e1, e2, e3;
  vec4 a = bg_theme_px(theme, q_bg, f, s, e1);
  vec4 ax = bg_theme_px(theme, q_bg + vec2(1.0, 0.0), f + vec2(1.0, 0.0), s, e2);
  vec4 ay = bg_theme_px(theme, q_bg + vec2(0.0, 1.0), f + vec2(0.0, 1.0), s, e3);
  n = normalize(vec3(-(ax.a - a.a) * 1.5, (ay.a - a.a) * 1.5, 1.0));
  emit = e1;
  lr = theme == 9 ? 1.0 : 0.0;
  return a.rgb;
}

// Texel del atlas para el tile id `vis` en coord local l (0..7).
vec4 atlas_texel(uint vis, ivec2 l) {
  ivec2 o = ivec2(int(vis % 16u), int(vis / 16u)) * 8;
  return texelFetch(u_atlas, o + clamp(l, ivec2(0), ivec2(7)), 0);
}
float atlas_h(uint vis, ivec2 l) { return atlas_texel(vis, l).a; }
vec4 sprite_texel(ivec2 cell, ivec2 l) {
  if (l.x < 0 || l.y < 0 || l.x > 15 || l.y > 15) return vec4(0.0);
  return texelFetch(u_sprites, cell * 16 + l, 0);
}
// Bisel de borde solo en lados sin vecino (máscara 4-bit: N=1 E=2 S=4 W=8).
void autotile_bevel(inout vec3 n, uint vis, ivec2 l) {
  uint m = vis & 15u;
  if (l.x == 0 && (m & 8u) == 0u) n = normalize(vec3(-1.0, 0.0, 1.0));
  else if (l.x == 7 && (m & 2u) == 0u) n = normalize(vec3(1.0, 0.0, 1.0));
  if (l.y == 0 && (m & 1u) == 0u) n = normalize(vec3(0.0, 1.0, 1.0));
  else if (l.y == 7 && (m & 4u) == 0u) n = normalize(vec3(0.0, -1.0, 1.0));
}

void main() {
  vec2 world = u_cam + vec2(v_uv.x * 320.0, (1.0 - v_uv.y) * 180.0);
  vec2 local = world - u_chunk;
  ivec2 t = ivec2(floor(local / 8.0));
  uvec3 cv = uvec3(0u);
  bool inside = t.x >= 0 && t.y >= 0 && t.x < 120 && t.y < 69;
  if (inside) cv = texelFetch(u_tiles, ivec2(t.x, t.y), 0).rgb;
  bool solid = cv.r != 0u;
  vec3 n = vec3(0.0, 0.0, 1.0);
  float emit = 0.0, lr = 1.0;
  vec3 albedo = vec3(0.05, 0.06, 0.10);
  float depth = 1.0;
  ivec2 l = ivec2(floor(local)) - t * 8;
  if (!solid && cv.g == 0u) albedo = backdrop(world, local, n, emit, lr);
  if (solid) {
    albedo = atlas_texel(cv.g, l).rgb;
    // Normal desde la altura del atlas (diferencias centrales) + bisel de borde.
    float dx = atlas_h(cv.g, l + ivec2(1, 0)) - atlas_h(cv.g, l - ivec2(1, 0));
    float dy = atlas_h(cv.g, l + ivec2(0, 1)) - atlas_h(cv.g, l - ivec2(0, 1));
    n = normalize(vec3(-dx, dy, 1.0));
    autotile_bevel(n, cv.g, l);
    depth = 0.5;
  } else if (cv.g != 0u) {
    albedo = atlas_texel(cv.g, l).rgb * 0.35;  // decorado de fondo (VIS sin COL)
  }
  if (solid || cv.g != 0u) { emit = 0.0; lr = 1.0; }
  // Flora subterránea (pasto animado, enredaderas), bichos (de suelo y alados) y elementos
  // exploratorios/artísticos (estelas rúnicas, candelabros, cristales y relicarios) en cada sala.
  if (!solid && inside) {
    ivec2 c_nb = clamp(ivec2(floor(local / vec2(320.0, 184.0))), ivec2(0), ivec2(2));
    int nb_idx = c_nb.y * 3 + c_nb.x;
    int r_theme = u_bg_theme[nb_idx];
    float r_seed = float(u_bg_seed[nb_idx] % 997) + 1.0;
    if (r_theme != 9) {
      vec2 corg = u_chunk + vec2(c_nb) * vec2(320.0, 184.0);
      vec2 rq = floor(world - corg);
      float wx = floor(world.x);
      bool floor_1 = (t.y + 1 < 69) && (texelFetch(u_tiles, ivec2(t.x, t.y + 1), 0).r != 0u);
      bool floor_2 = !floor_1 && (t.y + 2 < 69) && (texelFetch(u_tiles, ivec2(t.x, t.y + 2), 0).r != 0u);
      bool ceil_1  = (t.y > 0) && (texelFetch(u_tiles, ivec2(t.x, t.y - 1), 0).r != 0u);
      bool near_mech = false;
      for (int mi = 0; mi < u_marker_count; ++mi) {
        if (u_markers[mi].w >= 1.5 && u_markers[mi].w <= 3.5 &&
            abs(world.x - u_markers[mi].x) <= 11.0 && abs(world.y - u_markers[mi].y) <= 18.0) {
          near_mech = true;
          break;
        }
      }

      // 1) Elementos exploratorios y artísticos de sala (cada 6 tiles sobre pisos sólidos: 8×14 px)
      if (!near_mech && (floor_1 || floor_2) && int(mod(float(t.x), 6.0)) == 2 && t.x + 1 < 120) {
        int base_ty = floor_1 ? (t.y + 1) : (t.y + 2);
        bool wide_ok = texelFetch(u_tiles, ivec2(t.x + 1, base_ty), 0).r != 0u;
        if (wide_ok) {
          float py = float(floor_1 ? (7 - l.y) : (15 - l.y));
          float lx = float(l.x);
          int pkind = int(mod(float(t.x / 6 + base_ty), 4.0));
          bool pdrawn = false;
          vec3 pcol = vec3(0.0);
          float pemit = 0.0;
          if (pkind == 0 && py < 13.0 && lx >= 2.0 && lx <= 5.0) {
            // Estela / tótem rúnico con inscripciones encendidas
            pdrawn = true;
            bool rune = (lx >= 3.0 && lx <= 4.0 && (py == 4.0 || py == 7.0 || py == 10.0));
            pcol = rune ? vec3(0.38, 0.90, 0.98) : vec3(0.24, 0.25, 0.32);
            pemit = rune ? 0.55 : 0.0;
          } else if (pkind == 1 && py < 13.0) {
            // Candelabro de hierro forjado con 3 llamas titilantes
            float fl = floor(sin(u_time * 9.0 + lx * 2.1) * 0.6 + 0.5);
            bool stem = (lx >= 3.0 && lx <= 4.0 && py <= 8.0);
            bool arm  = (py >= 7.0 && py <= 8.0 && lx >= 1.0 && lx <= 6.0);
            bool wax  = ((lx == 1.0 || lx == 4.0 || lx == 6.0) && py >= 9.0 && py <= 10.0);
            bool fire = ((lx == 1.0 || lx == 4.0 || lx == 6.0) && py >= 11.0 && py <= 11.0 + fl);
            if (stem || arm || wax || fire) {
              pdrawn = true;
              pcol = fire ? vec3(1.0, 0.72, 0.22) : (wax ? vec3(0.82, 0.76, 0.64) : vec3(0.20, 0.18, 0.24));
              pemit = fire ? 0.82 : 0.0;
            }
          } else if (pkind == 2 && py < 11.0) {
            // Geoda de cristales arcanos y hongos bioluminiscentes
            bool sh1 = (lx >= 1.0 && lx <= 2.0 && py <= 6.0);
            bool sh2 = (lx >= 3.0 && lx <= 4.0 && py <= 9.0);
            bool sh3 = (lx >= 5.0 && lx <= 6.0 && py <= 5.0);
            if (sh1 || sh2 || sh3) {
              pdrawn = true;
              pcol = sh2 ? vec3(0.42, 0.85, 0.96) : vec3(0.68, 0.36, 0.88);
              pemit = (py >= 5.0) ? 0.52 : 0.22;
            }
          } else if (pkind == 3 && py < 13.0) {
            // Pedestal antiguo con espada ancestral clavada
            bool ped = (py <= 3.0 && lx >= 1.0 && lx <= 6.0);
            bool blade = (py >= 4.0 && py <= 11.0 && lx >= 3.0 && lx <= 4.0);
            bool guard = (py == 8.0 && lx >= 2.0 && lx <= 5.0);
            if (ped || blade || guard) {
              pdrawn = true;
              pcol = guard ? vec3(0.88, 0.70, 0.26) : (blade ? vec3(0.64, 0.72, 0.82) : vec3(0.26, 0.24, 0.28));
              pemit = guard ? 0.35 : 0.0;
            }
          }
          if (pdrawn) {
            albedo = pcol;
            n = normalize(vec3((lx - 3.5) * 0.18, -0.25, 1.0));
            depth = 0.46;
            emit = pemit;
            lr = 1.0;
          }
        }
      }

      if (u_foliage > 0) {
        vec3 g_root, g_mid, g_tip;
        grass_palette(r_theme, g_root, g_mid, g_tip);
        float sw_here = wind_sway(vec2(wx, world.y), r_seed);

        // 2) Telarañas en esquinas bajo techos (ceil_1 + pared lateral adyacente a ±1 tile)
        if (ceil_1) {
          bool wall_l = (t.x > 0) && (texelFetch(u_tiles, ivec2(t.x - 1, t.y), 0).r != 0u);
          bool wall_r = (t.x + 1 < 120) && (texelFetch(u_tiles, ivec2(t.x + 1, t.y), 0).r != 0u);
          float web_h = hash12(vec2(float(t.x), float(t.y)) + r_seed * 0.13);
          if ((wall_l || wall_r) && web_h > 0.28) {
            float wcx = wall_l ? float(l.x) : float(7 - l.x);
            float wcy = float(l.y);
            float vib = floor(sin(u_time * 7.5 + wx * 0.4 + r_seed) * clamp(abs(sw_here), 0.0, 1.4) * 0.75 + 0.5);
            float wr = length(vec2(wcx, wcy));
            bool spoke = (abs(wcx - wcy) <= 0.5 && wcx <= 6.0) ||
                         (abs(wcx * 2.0 - wcy) <= 0.6 && wcy <= 6.0) ||
                         (abs(wcx - wcy * 2.0) <= 0.6 && wcx <= 6.0);
            bool arc = (abs(wr - (3.2 + vib * 0.4)) < 0.46) || (abs(wr - (5.9 + vib * 0.6)) < 0.46);
            if (spoke || arc) {
              albedo = mix(albedo, vec3(0.64, 0.68, 0.75), 0.55);
              n = normalize(vec3(wall_l ? 0.25 : -0.25, 0.35, 1.0));
              depth = 0.45;
              emit = 0.0;
              lr = 1.0;
            }
          }
        }

        // 3) Enredaderas y cuerdas sueltas bajo techos (ceil_1 y extensión hasta 2 tiles)
        bool ceil_2 = !ceil_1 && (t.y > 1) &&
                      (texelFetch(u_tiles, ivec2(t.x, t.y - 1), 0).r == 0u) &&
                      (texelFetch(u_tiles, ivec2(t.x, t.y - 2), 0).r != 0u);
        if (ceil_1 || ceil_2) {
          float cy = ceil_1 ? float(l.y) : float(8 + l.y);
          int c_ty = ceil_1 ? t.y : (t.y - 1);
          for (int ox = -2; ox <= 2; ++ox) {
            float rx = wx + float(ox);
            int rx_tx = int(floor((rx - u_chunk.x) / 8.0));
            if (rx_tx < 0 || rx_tx >= 120) continue;
            if (texelFetch(u_tiles, ivec2(rx_tx, c_ty - 1), 0).r == 0u) continue;
            if (texelFetch(u_tiles, ivec2(rx_tx, c_ty), 0).r != 0u) continue;
            if (texelFetch(u_tiles, ivec2(rx_tx, t.y), 0).r != 0u) continue;
            float vrnd = hash12(vec2(rx + 17.0, float(c_ty) + r_seed * 0.19));
            bool is_cord = (vrnd > 0.89) && (mod(rx, 5.0) < 1.0);
            bool is_vine = (!is_cord) && (vrnd > 0.48) && (mod(rx, 3.0) < 1.1);
            if (!is_cord && !is_vine) continue;
            float vh = is_cord ? (6.0 + floor(hash12(vec2(rx, float(c_ty) + 3.0)) * 7.0))
                               : (3.0 + floor(hash12(vec2(rx + 9.0, float(c_ty))) * 9.0));
            if (cy >= vh) continue;
            float u = cy / max(1.0, vh - 1.0);
            float vx_off = clamp(floor(sw_here * u * u * 1.2 + 0.5), -2.0, 2.0);
            if (rx + vx_off == wx) {
              if (is_cord) {
                albedo = (mod(cy, 2.0) < 1.0) ? vec3(0.42, 0.31, 0.19) : vec3(0.56, 0.43, 0.27);
                emit = 0.0;
              } else {
                bool dew = (cy >= vh - 1.5 && hash12(vec2(rx, float(c_ty) + 9.0)) > 0.78);
                albedo = dew ? vec3(0.46, 0.92, 0.88) : (u < 0.35 ? g_root : (u < 0.75 ? g_mid : g_tip));
                emit = dew ? 0.35 : 0.0;
              }
              n = normalize(vec3(sw_here * 0.22, 0.4, 1.0));
              depth = 0.44;
              lr = 1.0;
              break;
            }
          }
        }

        // 4) Pasto pixel-art rediseñado + flores silvestres / hongos de catacumba sobre floor_1 && !near_mech
        if (floor_1 && !near_mech) {
          float py = float(7 - l.y);
          bool catacomb = (r_theme == 10 || r_theme == 12 || r_theme == 13 ||
                           r_theme == 4 || r_theme == 1 || r_theme == 2 || r_theme == 14);
          for (int ox = -2; ox <= 2; ++ox) {
            float rx = wx + float(ox);
            int rx_tx = int(floor((rx - u_chunk.x) / 8.0));
            if (rx_tx < 0 || rx_tx >= 120) continue;
            bool rx_floor = (t.y + 1 < 69) &&
                            (texelFetch(u_tiles, ivec2(rx_tx, t.y), 0).r == 0u) &&
                            (texelFetch(u_tiles, ivec2(rx_tx, t.y + 1), 0).r != 0u);
            if (!rx_floor) continue;

            float tuft = floor(rx / 5.0);
            float tuft_rnd = hash12(vec2(tuft, float(t.y) * 1.7 + r_seed * 0.11));
            if (tuft_rnd < 0.18) continue;  // claros de piedra entre matas

            float lx_t = mod(rx, 5.0);
            float blade_rnd = hash12(vec2(rx, float(t.y) * 2.3 + r_seed * 0.07));
            bool inner = (lx_t >= 1.0 && lx_t <= 3.0);
            if (!inner && blade_rnd < 0.42) continue;
            if (inner && blade_rnd < 0.22) continue;

            // Variantes deterministas de matas: cortas (2-3), medianas arqueadas (4-5), juncos altos (6-8)
            float bh = 2.0;
            float arch = 0.0;
            if (tuft_rnd < 0.46) {
              bh = 2.0 + floor(blade_rnd * 1.9);  // 2..3 px
              arch = (lx_t - 2.0) * 0.25;
            } else if (tuft_rnd < 0.78) {
              bh = inner ? (4.0 + floor(blade_rnd * 1.9)) : (2.0 + floor(blade_rnd * 1.5));  // 4..5 px
              arch = (lx_t - 2.0) * 0.45;
            } else {
              bh = inner ? (6.0 + floor(blade_rnd * 2.9)) : (3.0 + floor(blade_rnd * 2.0));  // 6..8 px
              arch = (lx_t - 2.0) * 0.30;
            }

            if (py < bh) {
              float u = py / max(1.0, bh - 1.0);
              float x_off = clamp(floor((sw_here * 1.15 + arch) * u * u + 0.5), -2.0, 2.0);
              if (rx + x_off == wx) {
                albedo = (u < 0.34) ? g_root : ((u < 0.72) ? g_mid : g_tip);
                n = normalize(vec3((sw_here * 0.25 + arch * 0.2), -0.45, 1.0));
                depth = 0.43;
                emit = 0.0;
                lr = 1.0;
                break;
              }
            }
          }

          // Flores silvestres o hongos chicos de catacumba (mecidos por wind_sway)
          float f_tuft = floor(wx / 5.0);
          float f_rnd = hash12(vec2(f_tuft + 13.0, float(t.y) + r_seed * 0.29));
          if (f_rnd > 0.74) {
            float anchor_x = f_tuft * 5.0 + 2.0;
            int ax_tx = int(floor((anchor_x - u_chunk.x) / 8.0));
            bool ax_ok = (ax_tx >= 0 && ax_tx < 120 && t.y + 1 < 69) &&
                         (texelFetch(u_tiles, ivec2(ax_tx, t.y), 0).r == 0u) &&
                         (texelFetch(u_tiles, ivec2(ax_tx, t.y + 1), 0).r != 0u);
            if (ax_ok) {
              if (catacomb) {
                float stem_h = (f_rnd > 0.88) ? 3.0 : 2.0;
                float top_off = clamp(floor(sw_here * 0.75 + 0.5), -1.0, 1.0);
                float cap_x = anchor_x + top_off;
                bool is_stem = (py < stem_h) && (wx == anchor_x + (py >= 1.0 ? top_off : 0.0));
                bool is_cap = (py == stem_h && abs(wx - cap_x) <= 1.0) || (py == stem_h + 1.0 && wx == cap_x);
                if (is_cap || is_stem) {
                  bool glow_m = hash12(vec2(f_tuft, r_seed + 4.0)) > 0.45;
                  vec3 cap_col = (r_theme == 10 || r_theme == 12 || r_theme == 13 || r_theme == 14)
                                     ? vec3(0.42, 0.84, 0.90)
                                     : vec3(0.78, 0.54, 0.28);
                  albedo = is_cap ? cap_col : vec3(0.74, 0.70, 0.62);
                  n = normalize(vec3((wx - cap_x) * 0.25, -0.5, 1.0));
                  depth = 0.428;
                  emit = (is_cap && glow_m) ? 0.30 : 0.0;
                  lr = 1.0;
                }
              } else {
                float stem_h = 3.0 + floor(fract(f_rnd * 17.0) * 2.5);
                float top_off = clamp(floor(sw_here * 0.95 + 0.5), -2.0, 2.0);
                float fl_x = anchor_x + top_off;
                float u_f = clamp(py / stem_h, 0.0, 1.0);
                float sx = anchor_x + floor(top_off * u_f + 0.5);
                bool is_stem = (py < stem_h) && (wx == sx);
                bool is_petal = (py == stem_h && abs(wx - fl_x) <= 1.0) || (py == stem_h + 1.0 && wx == fl_x);
                if (is_petal || is_stem) {
                  vec3 fl_col = (r_theme == 3 || r_theme == 11 || r_theme == 8)
                                    ? vec3(0.96, 0.68, 0.22)
                                    : (r_theme == 7 ? vec3(0.84, 0.66, 1.0)
                                                    : (r_theme == 15 ? vec3(0.72, 0.70, 1.0) : vec3(0.95, 0.88, 0.52)));
                  albedo = is_petal ? ((wx == fl_x && py == stem_h) ? vec3(1.0, 0.96, 0.78) : fl_col) : g_mid;
                  n = normalize(vec3(sw_here * 0.2, -0.5, 1.0));
                  depth = 0.428;
                  emit = is_petal ? 0.22 : 0.0;
                  lr = 1.0;
                }
              }
            }
          }
        }

        // 5) Hojas y partículas de polvo en el aire arrastradas por la brisa
        {
          float gust_spd = clamp(u_wind_gust, 0.35, 1.85);
          vec2 l_drift = vec2(u_time * 14.0 * gust_spd, u_time * 4.5);
          vec2 pp = world - l_drift;
          vec2 lc = floor(pp / 44.0);
          float lh = hash12(lc + r_seed * 0.31);
          if (lh < 0.38) {
            vec2 lbase = lc * 44.0 + vec2(10.0) + floor(vec2(hash12(lc + 1.3), hash12(lc + 5.7)) * 24.0);
            float lg = wind_sway(lbase + l_drift, r_seed);
            vec2 lpos = floor(lbase + vec2(lg * 3.5, sin(u_time * 2.2 + lh * 30.0) * 3.0));
            vec2 ld = floor(pp) - lpos;
            bool tilt = fract(u_time * 2.0 + lh * 12.0) > 0.5;
            bool leaf = (ld.y == 0.0 && (ld.x == 0.0 || (tilt && ld.x == 1.0))) ||
                        (!tilt && ld.x == 0.0 && ld.y == 1.0);
            if (leaf) {
              albedo = mix(g_mid, g_tip, 0.65);
              n = vec3(0.0, 0.0, 1.0);
              depth = 0.425;
              emit = 0.0;
              lr = 1.0;
            }
          }

          vec2 d_drift = vec2(u_time * 10.0 * gust_spd, u_time * 1.5);
          vec2 dp = world - d_drift;
          vec2 dc = floor(dp / 32.0);
          float dh = hash12(dc + r_seed * 0.71 + 19.0);
          if (dh < 0.30) {
            vec2 dbase = dc * 32.0 + vec2(6.0) + floor(vec2(hash12(dc + 2.9), hash12(dc + 8.1)) * 20.0);
            float dg = wind_sway(dbase + d_drift, r_seed);
            vec2 dpos = floor(dbase + vec2(dg * 2.5, cos(u_time * 1.6 + dh * 25.0) * 2.0));
            if (floor(dp) == dpos) {
              albedo = mix(albedo, vec3(0.75, 0.78, 0.72), 0.55);
              depth = 0.425;
              lr = 1.0;
            }
          }
        }
      }

      // 6) Bichos de suelo (escarabajos luminosos que caminan sobre el piso cada 32 px)
      if (floor_1 && !near_mech) {
        float py = float(7 - l.y);
        float seg = floor(wx / 32.0);
        float b_spd = 1.5 + fract(seg * 0.37 + r_seed * 0.1) * 0.9;
        float bx = floor(seg * 32.0 + 16.0 + sin(u_time * b_spd + seg * 2.3) * 9.0);
        float bdir = cos(u_time * b_spd + seg * 2.3) >= 0.0 ? 1.0 : -1.0;
        float dx = (wx - bx) * bdir;
        if (abs(dx) <= 2.0 && py >= 0.0 && py <= 2.5) {
          bool legs = (py == 0.0 && mod(wx + floor(u_time * 10.0), 2.0) < 1.0);
          bool shell = (py >= 1.0 && py <= 2.0 && abs(dx) <= 1.5);
          bool ant = (py == 2.0 && dx == 2.0);
          if (legs || shell || ant) {
            bool glow_tail = (shell && dx < -0.2);
            albedo = glow_tail ? vec3(0.48, 0.98, 0.62)
                               : (shell ? vec3(0.54, 0.34, 0.66) : vec3(0.18, 0.15, 0.22));
            n = normalize(vec3(dx * 0.25 * bdir, -0.4, 1.0));
            depth = 0.41;
            emit = glow_tail ? 0.72 : 0.0;
            lr = 1.0;
          }
        }
      }

      // 7) Bichos alados en el aire de cada sala (polillas dracónicas y luciérnagas con alas batientes)
      for (int bi = 0; bi < 4; ++bi) {
        float fk = float(bi);
        float bx = floor(42.0 + fk * 76.0 + sin(u_time * (1.2 + fk * 0.22) + r_seed + fk * 2.1) * 24.0);
        float by = floor(38.0 + mod(fk * 33.0 + r_seed * 7.0, 76.0) + cos(u_time * (1.7 + fk * 0.28) + fk) * 13.0);
        float flap = floor(sin(u_time * 18.0 + fk * 2.3) * 1.4);
        vec2 bd = rq - vec2(bx, by);
        bool body = (abs(bd.x) < 0.8 && abs(bd.y) <= 1.0);
        bool wing = (abs(abs(bd.x) - 1.5) <= 0.8 && abs(bd.y - flap) <= 1.0);
        if (body || wing) {
          albedo = body ? vec3(1.0, 0.88, 0.38) : ((bi % 2 == 0) ? vec3(0.45, 0.92, 0.98) : vec3(0.96, 0.52, 0.24));
          n = vec3(0.0, 0.0, 1.0);
          depth = 0.42;
          emit = body ? 0.80 : 0.52;
          lr = 1.0;
        }
      }
    }
  }
  // Agua: columna por columna, desde la superficie Hooke hasta el fondo.
  for (int b = 0; b < u_water_count; ++b) {
    int nc = u_water_cols[b];
    vec4 wr = u_water_rect[b];
    int base = b * 64;
    float cw = wr.z / float(nc);
    float fx = (world.x - wr.x) / cw;
    if (fx >= 0.0 && fx < float(nc) && world.y < wr.w) {
      int i = int(fx);
      float surf = u_water[base + i];
      if (world.y >= surf - 0.5) {
        float d = world.y - surf;
        vec3 wc = d < 1.0 ? vec3(0.55, 0.85, 1.0) : vec3(0.10, 0.28, 0.48);
        albedo = mix(albedo, wc, d < 1.0 ? 1.0 : 0.75);
        if (d < 2.0) {
          float sl = u_water[base + min(i + 1, nc - 1)] - u_water[base + max(i - 1, 0)];
          n = normalize(vec3(-sl * 0.5, 1.0, 0.8));
        }
        depth = min(depth, 0.4);
        emit = 0.0; lr = 1.0;
      }
    }
  }
  // Plataformas móviles: tiles del atlas, autotile 4 vecinos dentro del rect, depth 0.35.
  for (int i = 0; i < u_mover_count; ++i) {
    vec4 mr = u_mover_rect[i];
    vec2 rel = world - mr.xy;
    if (rel.x >= 0.0 && rel.y >= 0.0 && rel.x < mr.z && rel.y < mr.w) {
      int nw = max(int(floor(mr.z / 8.0 + 0.5)), 1);
      int nh = max(int(floor(mr.w / 8.0 + 0.5)), 1);
      ivec2 cell = ivec2(clamp(int(floor(rel.x / 8.0)), 0, nw - 1),
                         clamp(int(floor(rel.y / 8.0)), 0, nh - 1));
      ivec2 ml = ivec2(floor(rel)) - cell * 8;
      uint mask = 0u;
      if (cell.y > 0) mask |= 1u;
      if (cell.x < nw - 1) mask |= 2u;
      if (cell.y < nh - 1) mask |= 4u;
      if (cell.x > 0) mask |= 8u;
      uint vis = uint(u_mover_fam[i]) * 16u + mask;
      albedo = atlas_texel(vis, ml).rgb;
      float mdx = atlas_h(vis, ml + ivec2(1, 0)) - atlas_h(vis, ml - ivec2(1, 0));
      float mdy = atlas_h(vis, ml + ivec2(0, 1)) - atlas_h(vis, ml - ivec2(0, 1));
      n = normalize(vec3(-mdx, mdy, 1.0));
      autotile_bevel(n, vis, ml);
      depth = 0.35;
      emit = 0.0; lr = 1.0;
    }
  }
  // Pinchos pixel-art afilados por tramo horizontal (META 4): acero oscuro y punta carmesí
  for (int i = 0; i < u_hazard_count; ++i) {
    vec4 hz = u_hazards[i];
    if (world.x >= hz.x && world.x < hz.x + hz.z &&
        world.y >= hz.y && world.y < hz.y + 8.0) {
      float lx = mod(world.x - hz.x, 4.0);
      float ly = world.y - hz.y;
      // py = altura desde la base (0 = base apoyada, 7 = punta libre)
      float py = hz.w > 0.0 ? (7.5 - ly) : ly;
      float half_w = clamp((7.0 - py) * 0.29 + 0.35, 0.35, 2.0);
      float dx = abs(lx - 2.0);
      if (dx <= half_w && py >= 0.0 && py < 7.6) {
        bool tip = py > 4.9;
        bool edge = dx > half_w - 0.55 || py < 1.1;
        albedo = tip ? vec3(0.86, 0.14, 0.18)
                     : (edge ? vec3(0.18, 0.20, 0.25)
                             : (lx < 2.0 ? vec3(0.62, 0.68, 0.78) : vec3(0.36, 0.40, 0.48)));
        n = normalize(vec3((lx < 2.0 ? -0.55 : 0.55), hz.w > 0.0 ? -0.25 : 0.25, 1.0));
        depth = 0.34;
        emit = tip ? 0.25 : 0.0;
        lr = 1.0;
      }
    }
  }
  // Marcadores (actores, santuarios de checkpoint, abre-puertas y flechas guía)
  for (int i = 0; i < u_marker_count; ++i) {
    vec4 m = u_markers[i];
    vec2 d = world - m.xy;
    if (m.w < 1.5) {
      bool hit = m.w < 0.5 ? dot(d, d) <= m.z * m.z : max(abs(d.x), abs(d.y)) <= m.z;
      if (hit) {
        albedo = u_marker_colors[i];
        n = m.w < 0.5 && m.z > 1.5 ? normalize(vec3(d.x / m.z, -d.y / m.z, 1.0)) : vec3(0.0, 0.0, 1.0);
        depth = 0.3;
        emit = 0.0; lr = 1.0;
      }
    } else if (m.w < 2.5) {
      // shape == 2: Santuario de Checkpoint pixel-art (13×20 px, cristal cian inactivo / llama esmeralda-dorada activo)
      float fx = floor(world.x - m.x);
      float fy = floor(world.y - m.y);
      if (abs(fx) <= 6.0 && fy >= -13.0 && fy <= 7.0) {
        bool is_on = u_marker_colors[i].g > 0.8;
        float bob = floor(sin(u_time * 4.5 + m.x * 0.1) * 1.2);
        float by = fy + 9.0 - bob;
        vec3 gem_c = is_on ? vec3(0.28, 1.0, 0.58) : vec3(0.28, 0.88, 1.0);
        vec3 core_c = is_on ? vec3(1.0, 0.96, 0.55) : vec3(0.86, 0.98, 1.0);
        bool base = (fy >= 4.0 && fy <= 7.0 && abs(fx) <= (fy >= 6.0 ? 6.0 : 4.5));
        bool pillar = (fy >= -4.0 && fy < 4.0 && abs(fx) <= (abs(fy + 1.0) <= 1.0 ? 4.5 : 2.5));
        float gd = abs(fx) + abs(by);
        bool gem = (fy >= -13.0 && fy <= -4.0 && gd <= 3.5);
        bool halo = (fy >= -13.0 && fy <= -4.0 && abs(length(vec2(fx, by)) - 4.8) < 0.75);
        if (gem || halo || pillar || base) {
          if (gem) {
            albedo = (gd <= 1.5) ? core_c : gem_c;
            emit = (gd <= 1.5) ? 0.98 : 0.82;
          } else if (halo) {
            albedo = gem_c;
            emit = is_on ? 0.85 : 0.55;
          } else if (pillar) {
            bool rune = (abs(fx) <= 0.8 && fy >= -3.0 && fy <= 2.0);
            albedo = rune ? gem_c : (abs(fx) >= 2.0 ? vec3(0.18, 0.20, 0.26) : vec3(0.32, 0.35, 0.44));
            emit = rune ? (is_on ? 0.85 : 0.55) : 0.0;
          } else {
            bool trim = (fy == 4.0 || fy == 6.0) && abs(fx) <= 3.5;
            albedo = trim ? (is_on ? vec3(0.88, 0.74, 0.28) : vec3(0.26, 0.54, 0.68)) : vec3(0.22, 0.24, 0.30);
            emit = trim ? 0.30 : 0.0;
          }
          n = normalize(vec3(fx * 0.14, (fy - 2.0) * 0.08, 1.0));
          depth = 0.29;
          lr = 1.0;
        }
      }
    } else if (m.w < 3.5) {
      // shape == 3: Abre-puertas / Switch pixel-art elevado (11×18 px, orbe ámbar pulsante / verde encendido)
      float fx = floor(world.x - m.x);
      float fy = floor(world.y - m.y);
      if (abs(fx) <= 6.0 && fy >= -11.0 && fy <= 7.0) {
        bool is_on = u_marker_colors[i].g > 0.8;
        vec3 orb_c = is_on ? vec3(0.24, 1.0, 0.52) : vec3(1.0, 0.56, 0.12);
        vec3 core_c = is_on ? vec3(0.88, 1.0, 0.82) : vec3(1.0, 0.94, 0.55);
        float tilt = is_on ? 1.5 : -1.5;
        float ox = tilt, oy = -6.0;
        float od = length(vec2(fx - ox, fy - oy));
        bool orb = (od <= 3.2);
        bool ring = (!is_on && abs(od - (4.4 + 0.5 * sin(u_time * 6.0))) < 0.7);
        bool shaft = (fy >= -3.0 && fy < 3.0 && abs(fx - tilt * ((3.0 - fy) / 6.0)) <= 1.0);
        bool ped = (fy >= 3.0 && fy <= 7.0 && abs(fx) <= (fy >= 5.0 ? 5.0 : 3.5));
        if (orb || ring || shaft || ped) {
          if (orb) {
            albedo = (od <= 1.4) ? core_c : orb_c;
            emit = 0.95;
          } else if (ring) {
            albedo = vec3(1.0, 0.78, 0.25);
            emit = 0.85;
          } else if (shaft) {
            albedo = vec3(0.72, 0.76, 0.84);
            emit = 0.15;
          } else {
            bool led = (fy == 5.0 && abs(fx) <= 2.5);
            albedo = led ? orb_c : vec3(0.28, 0.26, 0.34);
            emit = led ? 0.80 : 0.0;
          }
          n = normalize(vec3(fx * 0.15, (fy - 2.0) * 0.1, 1.0));
          depth = 0.285;
          lr = 1.0;
        }
      }
    } else if (m.w < 4.5) {
      // shape == 4: Flecha guía pixel-art (indica hacia dónde ir para accionar puertas pendientes)
      vec2 rel = floor(world - m.xy);
      if (abs(rel.x) <= 6.0 && abs(rel.y) <= 6.0) {
        vec2 dir_v = u_marker_colors[i].xy;
        float len_v = max(0.001, length(dir_v));
        vec2 fwd = dir_v / len_v;
        vec2 perp = vec2(-fwd.y, fwd.x);
        float along = dot(rel, fwd);
        float side = abs(dot(rel, perp));
        bool head = (along >= -0.5 && along <= 4.8 && side <= (4.8 - along) * 0.95);
        bool tail = (along >= -4.5 && along < 0.2 && side <= 1.45);
        if (head || tail) {
          bool border = (head && side > (4.8 - along) * 0.95 - 0.85) || (tail && (side > 0.85 || along < -3.7));
          bool cyan_style = u_marker_colors[i].z > 0.5;
          vec3 fill_c = cyan_style ? vec3(0.38, 0.96, 1.0) : vec3(1.0, 0.86, 0.24);
          albedo = border ? vec3(0.14, 0.10, 0.08) : fill_c;
          n = vec3(0.0, 0.0, 1.0);
          depth = 0.26;
          emit = border ? 0.25 : 0.95;
          lr = 1.0;
        }
      }
    }
  }
  // Bosses pixel-art (Coloso del Sello 24×16 y Wyrm Ancestral 32×22) con corona dorada del Wyrm.
  for (int bi = 0; bi < u_boss_count; ++bi) {
    vec4 br = u_boss_rect[bi];
    vec4 bs = u_boss_state[bi];
    int kind = int(floor(bs.x + 0.5));
    float dir = bs.y >= 0.0 ? 1.0 : -1.0;
    int phase = int(floor(bs.z + 0.5));
    float hits = bs.w;
    float tell = (phase == 1 || phase == 3) ? 1.0 : 0.0;
    float fx = floor(world.x - br.x) * dir;
    float fy = floor(world.y - (br.y - br.w));
    if (kind == 4) {
      // Sub-boss Pepe: bola panzona/embarazada de vestido verde que se arrastra como babosa.
      float slug_phase = max(0.0, abs(bs.y) - 1.0);
      float enraged_f = step(3.0, hits);
      float pulse = sin(slug_phase);
      float stretch_x = (phase == 2) ? 0.86 : ((phase == 1) ? 1.18 : (1.0 + 0.16 * pulse));
      float stretch_y = (phase == 2) ? 1.16 : ((phase == 1) ? 0.80 : (1.0 - 0.11 * pulse));
      float jitter_x = (phase == 1) ? sin(u_time * 42.0) * 0.6 : 0.0;
      vec2 base = vec2(br.x + jitter_x, br.y);
      vec2 rel = floor(world - base);
      float lx = rel.x * dir;
      float ly = rel.y;  // 0 en el suelo, negativo hacia arriba
      if (abs(lx) <= 18.0 && ly >= -27.0 && ly <= 2.0) {
        // 1) Estela húmeda de baba verde pegada al piso detrás de Pepe.
        bool slime_trail = (phase != 2 && ly >= -1.0 && ly <= 1.0 && lx >= -17.0 && lx <= -7.0 &&
                            sin(lx * 0.75 - slug_phase * 1.3) > -0.35);
        // Coordenadas deformadas por la contracción/estiramiento peristáltico de babosa.
        float sx = lx / stretch_x;
        float sy = ly / stretch_y;
        float foot_wave = (phase != 2 && sy >= -4.5) ? sin(sx * 0.55 - slug_phase * 1.5) * 0.9 : 0.0;
        float sy_w = sy + foot_wave;

        // 2) Cuerpo de bola embarazada (elipse regordeta + gran panza prominente al frente) cubierta por vestido verde.
        float body_d = ((sx + 1.2) * (sx + 1.2)) / 100.0 + ((sy_w + 9.5) * (sy_w + 9.5)) / 78.0;
        float belly_d = ((sx - 4.4) * (sx - 4.4)) / 66.0 + ((sy_w + 8.0) * (sy_w + 8.0)) / 56.0;
        bool dress_skirt = (sy_w >= -4.5 && sy_w <= -0.5 && sx >= -11.5 && sx <= 11.2);
        bool in_dress = (body_d <= 1.0 || belly_d <= 1.0 || dress_skirt) && sy_w <= -0.5 && sy_w >= -18.5;

        // 3) Pie de babosa pegado al suelo debajo del ruedo del vestido.
        bool slug_foot = (sy_w > -1.2 && sy_w <= 1.0 && sx >= -12.5 && sx <= 11.5);

        // 4) Cabeza expresiva sobre el escote + dos antenitas de babosa que oscilan.
        float head_d = ((sx - 1.2) * (sx - 1.2)) / 26.0 + ((sy + 19.6) * (sy + 19.6)) / 19.0;
        bool in_head = (head_d <= 1.0);
        float sway = sin(slug_phase * 1.15) * 1.2;
        bool ant_l = (abs(sx - (-0.8 + sway * 0.4)) <= 0.7 && sy >= -25.0 && sy <= -22.5);
        bool ant_r = (abs(sx - (3.4 + sway * 0.6)) <= 0.7 && sy >= -25.5 && sy <= -22.5);
        bool ant_tip = (length(vec2(sx - (-0.8 + sway * 0.4), sy + 25.2)) <= 1.15) ||
                       (length(vec2(sx - (3.4 + sway * 0.6), sy + 25.7)) <= 1.15);

        if (in_dress || in_head || slug_foot || ant_l || ant_r || ant_tip || slime_trail) {
          vec3 col = vec3(0.18, 0.58, 0.28);
          float e = 0.0;
          if (ant_tip) {
            col = (tell > 0.5 || enraged_f > 0.5) ? vec3(0.98, 0.92, 0.32) : vec3(0.58, 0.96, 0.42);
            e = 0.68;
          } else if (ant_l || ant_r) {
            col = vec3(0.32, 0.62, 0.30);
          } else if (in_head) {
            bool head_edge = (head_d > 0.74);
            bool eye_w = (abs(sx - 3.3) <= 1.3 && abs(sy + 20.1) <= 1.2);
            bool pupil = (abs(sx - 3.9) <= 0.6 && abs(sy + 20.0) <= 0.7);
            bool cheek = (abs(sx - 1.4) <= 1.0 && abs(sy + 18.2) <= 0.7);
            bool mouth = (sx >= 2.2 && sx <= 4.4 && abs(sy + 17.6) <= 0.5);
            if (pupil) {
              col = (tell > 0.5 || enraged_f > 0.5) ? vec3(1.0, 0.25, 0.16) : vec3(0.08, 0.14, 0.10);
              e = (tell > 0.5 || enraged_f > 0.5) ? 0.90 : 0.0;
            } else if (eye_w) {
              col = tell > 0.5 ? vec3(1.0, 0.96, 0.55) : vec3(0.95, 0.98, 0.88);
              e = 0.35;
            } else if (mouth) {
              col = vec3(0.24, 0.14, 0.18);
            } else if (cheek) {
              col = vec3(0.88, 0.54, 0.58);
            } else if (head_edge) {
              col = vec3(0.18, 0.32, 0.18);
            } else {
              col = vec3(0.70, 0.84, 0.58);  // piel verdosa pálida de babosa
            }
          } else if (in_dress) {
            bool outer_edge = ((body_d > 0.80 && belly_d > 0.84) || (belly_d > 0.84 && body_d > 0.84)) && !dress_skirt;
            bool collar = (sy_w <= -16.2 && sy_w >= -18.2 && abs(sx - 1.0) <= 5.2);
            bool ribbon = (abs(sy_w + 13.0 + (sx - 2.0) * 0.08) <= 0.95 && sx >= -7.5 && sx <= 10.0);
            bool ruffle = (sy_w >= -2.6 && sy_w <= -0.5);
            float pleat = sin(sx * 0.95 + (sy_w + 10.0) * 0.15);
            // Sombreado de bola embarazada: panza iluminada arriba/adelante, sombra profunda atrás/abajo.
            bool belly_hi = (belly_d <= 0.58 && sy_w < -6.5 && sx > 1.5);
            if (ribbon) {
              col = (enraged_f > 0.5) ? vec3(1.0, 0.86, 0.30) : vec3(0.86, 0.94, 0.44);
              e = 0.25;
            } else if (collar || ruffle) {
              col = vec3(0.44, 0.84, 0.46);
            } else if (outer_edge) {
              col = vec3(0.06, 0.22, 0.11);
            } else if (belly_hi) {
              col = vec3(0.36, 0.78, 0.38);  // brillo sobre la panza redonda del vestido verde
            } else if (pleat < -0.35 || sx < -5.0) {
              col = vec3(0.10, 0.38, 0.18);  // pliegues en sombra verde bosque
            } else {
              col = vec3(0.18, 0.58, 0.28);  // verde esmeralda base del vestido
            }
            if (tell > 0.5) col += vec3(0.14, 0.18, 0.06);
          } else if (slug_foot) {
            bool sheen = (sin(sx * 0.9 - slug_phase * 2.0) > 0.25);
            col = sheen ? vec3(0.56, 0.92, 0.46) : vec3(0.34, 0.66, 0.32);
            e = sheen ? 0.30 : 0.10;
          } else {
            // Estela de baba brillante en el piso.
            col = vec3(0.46, 0.88, 0.40);
            e = 0.32;
          }
          albedo = col;
          n = normalize(vec3(lx * 0.06, (ly + 10.0) * 0.07, 1.0));
          depth = 0.25;
          emit = e;
          lr = 1.0;
        }
      }
    } else if (kind != 2) {
      // Coloso Acorazado / Centinela: kind 0 = Carcelero Carmesí, kind 1 = Arconte Abisal, kind 3 = Centinela Sumergido
      if (abs(fx) <= 14.0 && fy >= -2.0 && fy < 18.0) {
        float stride = (phase == 0 || phase == 3) ? floor(sin(u_time * 12.0 + sign(fx) * 1.57) * 1.5) : 0.0;
        vec3 arm_hi = kind == 3 ? vec3(0.16, 0.46, 0.52) : (kind == 1 ? vec3(0.42, 0.24, 0.58) : vec3(0.56, 0.16, 0.20));
        vec3 arm_lo = kind == 3 ? vec3(0.08, 0.22, 0.28) : (kind == 1 ? vec3(0.18, 0.11, 0.28) : vec3(0.24, 0.08, 0.11));
        vec3 trim   = kind == 3 ? vec3(0.35, 0.85, 0.90) : (kind == 1 ? vec3(0.75, 0.56, 0.95) : vec3(0.78, 0.48, 0.22));
        vec3 glow_c = kind == 3 ? vec3(0.40, 0.95, 0.88) : (kind == 1 ? vec3(0.95, 0.38, 0.88) : vec3(1.0, 0.48, 0.14));
        if (tell > 0.5) { arm_hi += vec3(0.22, 0.12, 0.08); glow_c = vec3(1.0, 0.85, 0.28); }
        bool drawn = false;
        vec3 col = arm_lo;
        float e = 0.0;
        vec2 norm_xy = vec2(fx * 0.07 * dir, (fy - 8.0) * 0.08);
        // 1) Corona dorada del Wyrm (punto débil superior: fy -1..2, abs(fx) <= 4)
        bool prong = (fy <= 0.0 && (abs(fx) < 0.8 || abs(abs(fx) - 3.0) < 0.9));
        bool band  = (fy >= 0.0 && fy <= 2.0 && abs(fx) <= 3.5);
        if ((fy >= -1.0 && prong) || band) {
          drawn = true;
          bool gem = (abs(fx) < 1.0 && fy == 1.0);
          col = gem ? vec3(0.45, 0.95, 1.0) : vec3(1.0, 0.84, 0.24);
          e = gem ? 0.85 : 0.52;
          norm_xy = vec2(0.0, -0.45);
        }
        // 2) Cuernos curvos laterales (abs(fx) 6..11, fy 0..5)
        else if (abs(fx) >= 6.0 && abs(fx) <= 11.0 && fy >= 0.0 && fy <= 5.0 &&
                 abs(fy - (5.0 - (abs(fx) - 6.0) * 0.85)) <= 1.3) {
          drawn = true;
          col = mix(vec3(0.62, 0.54, 0.44), vec3(0.88, 0.80, 0.66), (5.0 - fy) * 0.2);
          norm_xy = vec2(sign(fx) * 0.45 * dir, -0.35);
        }
        // 3) Yelmo, hombreras segmentadas y torso acorazado (fy 2..12)
        else if (fy >= 2.0 && fy <= 12.0 && abs(fx) <= (fy < 6.0 ? 6.5 : 10.5)) {
          drawn = true;
          bool edge = abs(fx) >= (fy < 6.0 ? 5.5 : 9.5) || fy == 2.0 || fy == 12.0;
          bool pauldron = fy >= 5.0 && fy <= 9.0 && abs(fx) >= 6.0;
          bool visor = (fy >= 4.0 && fy <= 5.0 && fx >= -2.0 && fx <= 5.0);
          bool eye = (fy == 4.0 && (abs(fx - 1.0) < 0.8 || abs(fx - 4.0) < 0.8));
          bool core = (fy >= 7.0 && fy <= 10.0 && abs(fx - 0.5) <= 2.5);
          if (eye) {
            col = vec3(1.0, 0.92, 0.35);
            e = 0.85;
          } else if (visor) {
            col = vec3(0.06, 0.04, 0.08);
          } else if (core) {
            float pulse = 0.65 + 0.35 * sin(u_time * (6.0 + hits * 3.0));
            bool inner = (fy >= 8.0 && fy <= 9.0 && abs(fx - 0.5) <= 1.2);
            col = inner ? vec3(1.0, 0.90, 0.45) : glow_c * pulse;
            e = inner ? 0.80 : (0.45 + 0.35 * tell);
          } else if (pauldron) {
            bool rib = mod(floor(abs(fx) + fy), 3.0) < 1.0;
            col = rib ? trim : arm_hi;
          } else {
            col = edge ? arm_lo : mix(arm_lo, arm_hi, 0.65);
          }
        }
        // 4) Guantelete / garra frontal (fx 9..13, fy 7..11)
        else if (fx >= 9.0 && fx <= 13.0 && fy >= 7.0 && fy <= 11.0) {
          drawn = true;
          col = (fx >= 12.0) ? vec3(0.92, 0.86, 0.72) : trim;
          e = (tell > 0.5 && fx >= 12.0) ? 0.45 : 0.0;
        }
        // 5) Grebas / piernas articuladas (fy 12..15)
        else if (fy >= 12.0 && fy < 16.0 && abs(abs(fx) - 4.5) <= 2.5) {
          float leg_y = fy + (fx > 0.0 ? stride : -stride) * 0.5;
          if (leg_y < 15.8) {
            drawn = true;
            col = (fy >= 14.0) ? trim * 0.75 : arm_lo;
          }
        }
        if (drawn) {
          albedo = clamp(col, 0.0, 1.0);
          n = normalize(vec3(norm_xy, 1.0));
          depth = 0.29;
          emit = e;
          lr = 1.0;
        }
      }
    } else {
      // Wyrm Ancestral (32×22 px): dragón alado multipatrón con escamas, alas membranosas y fauces ígneas
      if (fx >= -18.0 && fx <= 17.0 && fy >= -2.0 && fy < 22.0) {
        float flap = floor(sin(u_time * (phase >= 2 ? 18.0 : 7.0)) * 2.5);
        float stride = (phase == 0 || phase == 3) ? floor(sin(u_time * 11.0 + sign(fx) * 1.57) * 1.5) : 0.0;
        vec3 sc_hi = vec3(0.68, 0.14, 0.18) + vec3(0.20, 0.12, 0.04) * tell;
        vec3 sc_lo = vec3(0.28, 0.06, 0.10);
        vec3 belly = vec3(0.82, 0.56, 0.22);
        bool drawn = false;
        vec3 col = sc_lo;
        float e = 0.0;
        vec2 norm_xy = vec2(fx * 0.05 * dir, (fy - 11.0) * 0.06);
        // 1) Corona dorada del Wyrm sobre el cráneo (fx 1..8, fy -1..2)
        bool c_prong = (fy <= 0.0 && (abs(fx - 2.0) < 0.8 || abs(fx - 4.5) < 0.8 || abs(fx - 7.0) < 0.8));
        bool c_band  = (fy >= 0.0 && fy <= 2.0 && fx >= 1.5 && fx <= 7.5);
        if ((fy >= -1.0 && c_prong) || c_band) {
          drawn = true;
          bool gem = (abs(fx - 4.5) < 1.0 && fy == 1.0);
          col = gem ? vec3(0.50, 0.96, 1.0) : vec3(1.0, 0.86, 0.25);
          e = gem ? 0.90 : 0.58;
          norm_xy = vec2(0.0, -0.45);
        }
        // 2) Cuernos dracónicos barridos hacia atrás (fx -5..2, fy 0..4)
        else if (fx >= -5.0 && fx <= 2.0 && fy >= 0.0 && fy <= 4.5 &&
                 abs(fy - (1.0 + (fx + 5.0) * 0.42)) <= 1.2) {
          drawn = true;
          col = mix(vec3(0.58, 0.48, 0.36), vec3(0.92, 0.82, 0.64), (2.0 - fx) / 7.0);
          norm_xy = vec2(-0.35 * dir, -0.35);
        }
        // 3) Cabeza, hocico escamado y fauces en llamas (fx 2..16, fy 2..10)
        else if (fx >= 2.0 && fx <= 16.0 && fy >= 2.0 && fy <= 10.0 &&
                 (fy <= 7.0 || (fx <= 14.0 && fy <= (tell > 0.5 || phase == 2 ? 10.0 : 8.5)))) {
          drawn = true;
          bool eye = (fx >= 6.0 && fx <= 8.0 && fy >= 3.5 && fy <= 5.0);
          bool nostril = (fx >= 14.0 && fx <= 15.0 && fy == 4.0);
          bool maw = (fx >= 7.0 && fx <= 14.5 && fy >= 7.0 && fy <= 9.0);
          bool fang = (maw && fy == 7.0 && mod(fx, 2.0) < 1.0);
          if (eye) {
            col = vec3(1.0, 0.92, 0.32);
            e = 0.92;
          } else if (fang) {
            col = vec3(0.95, 0.92, 0.86);
          } else if (maw && (tell > 0.5 || phase >= 2)) {
            col = vec3(1.0, 0.52, 0.12);
            e = 0.88;
          } else if (nostril) {
            col = vec3(1.0, 0.45, 0.10);
            e = 0.65;
          } else {
            bool sc = mod(fx + fy, 2.0) < 1.0;
            col = sc ? sc_hi : sc_lo;
          }
          norm_xy = vec2(0.35 * dir, (fy - 5.0) * 0.1);
        }
        // 4) Alas membranosas batientes con nervaduras de brasa (fx -13..3, fy 1..13)
        else if (fx >= -13.0 && fx <= 3.0 && fy >= 1.0 + flap && fy <= 12.0 + flap &&
                 fy <= 13.0 + flap - abs(fx + 5.0) * 0.35) {
          drawn = true;
          float wy = fy - flap;
          bool rib = abs(wy - 2.0) < 1.0 || abs(fx + 12.0) < 1.0 || abs(fx + 7.0 + (wy - 2.0) * 0.4) < 0.9 ||
                     abs(fx + 2.0 + (wy - 2.0) * 0.3) < 0.9;
          col = rib ? vec3(0.76, 0.26, 0.18) : vec3(0.34, 0.08, 0.14);
          e = rib ? (0.22 + 0.38 * tell) : 0.05;
          norm_xy = vec2(-0.25 * dir, -0.30);
        }
        // 5) Torso acorazado de escamas, pecho dorado y núcleo ígneo (fx -9..8, fy 7..17)
        else if (fx >= -9.0 && fx <= 8.0 && fy >= 7.0 && fy <= 17.0 &&
                 (fx * fx) / 81.0 + ((fy - 12.0) * (fy - 12.0)) / 30.0 <= 1.05) {
          drawn = true;
          bool underbelly = (fx >= 2.0 && fy >= 9.0 && fy <= 16.0);
          bool heart = (abs(fx - 1.0) <= 2.0 && abs(fy - 12.0) <= 2.0);
          if (heart) {
            float p = 0.65 + 0.35 * sin(u_time * (7.0 + hits * 3.0));
            col = vec3(1.0, 0.58, 0.16) * p;
            e = 0.55 + 0.35 * tell;
          } else if (underbelly) {
            col = (mod(fy, 2.0) < 1.0) ? belly : belly * 0.72;
          } else {
            bool sc = mod(fx + floor(fy * 0.5) * 2.0, 3.0) < 1.0;
            col = sc ? sc_hi : sc_lo;
          }
        }
        // 6) Cola espinosa (fx -17..-8, fy 12..17)
        else if (fx >= -17.0 && fx < -8.0 &&
                 abs(fy - (14.5 + sin((fx + u_time * 8.0) * 0.45) * 1.6)) <= (18.0 + fx) * 0.28 + 0.8) {
          drawn = true;
          bool spike = mod(fx, 3.0) < 1.0 && fy < 14.5;
          col = spike ? belly : sc_hi * 0.8;
        }
        // 7) Garras / patas dracónicas (fy 17..21)
        else if (fy >= 17.0 && fy < 22.0 && (abs(fx - 4.0) <= 2.5 || abs(fx + 5.0) <= 2.5)) {
          float ly = fy + (fx > 0.0 ? stride : -stride) * 0.5;
          if (ly < 21.8) {
            drawn = true;
            col = (fy >= 20.0) ? vec3(0.92, 0.84, 0.66) : sc_lo;
          }
        }
        if (drawn) {
          albedo = clamp(col, 0.0, 1.0);
          n = normalize(vec3(norm_xy, 1.0));
          depth = 0.29;
          emit = e;
          lr = 1.0;
        }
      }
    }
  }
  // Sprites pixel-art 16×16 (protagonista, huevos de dragón, reliquias) con normales por altura.
  for (int i = 0; i < u_sprite_count; ++i) {
    vec4 sr = u_sprite_rect[i];
    bool flip_y = sr.w < -0.5;
    vec2 rel;
    if (i == u_player_sprite_idx && (u_hero_presence > 0 || abs(u_player_squash.x - 1.0) > 0.005 || abs(u_player_squash.y - 1.0) > 0.005)) {
      vec2 sq = clamp(u_player_squash, vec2(0.65), vec2(1.85));
      vec2 pivot = vec2(0.0, flip_y ? -6.0 : 6.0);
      vec2 ofs = world - sr.xy;
      vec2 unscaled = (ofs - pivot) / sq + pivot;
      rel = floor(unscaled + vec2(8.0, 8.0));
    } else {
      rel = floor(world - sr.xy + vec2(8.0, 8.0));
    }
    bool is_hero_aura_box = (i == u_player_sprite_idx && u_hero_presence > 0);
    float box_min = is_hero_aura_box ? -1.0 : 0.0;
    float box_max = is_hero_aura_box ? 17.0 : 16.0;
    if (rel.x >= box_min && rel.y >= box_min && rel.x < box_max && rel.y < box_max) {
      int raw_c = int(floor(abs(sr.z) + 0.5));
      int raw_r = int(floor(abs(sr.w) + 0.5));
      bool flip_x = sr.z < -0.5;
      int col = clamp(flip_x ? raw_c - 1 : raw_c, 0, 15);
      int row = clamp(flip_y ? raw_r - 1 : raw_r, 0, 7);
      int lx = int(rel.x), ly = int(rel.y);
      bool in_cell = (lx >= 0 && ly >= 0 && lx < 16 && ly < 16);
      ivec2 sl = ivec2(flip_x ? 15 - lx : lx, flip_y ? 15 - ly : ly);
      ivec2 cell = ivec2(col, row);
      vec4 sp = in_cell ? sprite_texel(cell, sl) : vec4(0.0);
      if (sp.a > 0.002) {
        vec4 tint = u_sprite_tint[i];
        albedo = clamp(sp.rgb * tint.rgb, 0.0, 1.0);
        float ar = sprite_texel(cell, sl + ivec2(1, 0)).a;
        float al = sprite_texel(cell, sl - ivec2(1, 0)).a;
        float ad = sprite_texel(cell, sl + ivec2(0, 1)).a;
        float au = sprite_texel(cell, sl - ivec2(0, 1)).a;
        ar = ar > 0.002 ? ar : sp.a * 0.4;
        al = al > 0.002 ? al : sp.a * 0.4;
        ad = ad > 0.002 ? ad : sp.a * 0.4;
        au = au > 0.002 ? au : sp.a * 0.4;
        float dx = (ar - al) * (flip_x ? -1.0 : 1.0);
        float dy = (ad - au) * (flip_y ? -1.0 : 1.0);
        n = normalize(vec3(-dx * 1.8, dy * 1.8, 1.0));
        float self_emit = sp.a > 0.94 ? (sp.a - 0.94) * 12.0 : 0.0;
        emit = clamp(self_emit + tint.a, 0.0, 1.0);
        lr = 1.0;
        depth = 0.28;
      } else if (is_hero_aura_box) {
        float sample_a = 0.0;
        if (sl.x + 1 >= 0 && sl.x + 1 < 16 && sl.y >= 0 && sl.y < 16) sample_a = max(sample_a, sprite_texel(cell, sl + ivec2(1, 0)).a);
        if (sl.x - 1 >= 0 && sl.x - 1 < 16 && sl.y >= 0 && sl.y < 16) sample_a = max(sample_a, sprite_texel(cell, sl - ivec2(1, 0)).a);
        if (sl.x >= 0 && sl.x < 16 && sl.y + 1 >= 0 && sl.y + 1 < 16) sample_a = max(sample_a, sprite_texel(cell, sl + ivec2(0, 1)).a);
        if (sl.x >= 0 && sl.x < 16 && sl.y - 1 >= 0 && sl.y - 1 < 16) sample_a = max(sample_a, sprite_texel(cell, sl - ivec2(0, 1)).a);
        if (sample_a > 0.002) {
          float pulse = 0.85 + 0.15 * sin(u_time * 5.0);
          vec3 aura_c = u_hero_presence == 1 ? vec3(0.55, 0.82, 0.98)
                      : (u_hero_presence == 2 ? vec3(1.0, 0.62, 0.22) : vec3(1.0, 0.88, 0.36));
          float aura_e = u_hero_presence == 1 ? 0.35 : (u_hero_presence == 2 ? 0.65 * pulse : 0.88 * pulse);
          albedo = aura_c;
          n = vec3(0.0, 0.0, 1.0);
          emit = aura_e;
          lr = 1.0;
          depth = 0.285;
        }
      }
    }
  }
  // FG: primer plano, sobre los actores (depth 0.2). Mismo atlas que VIS; id = canal B.
  if (inside && cv.b != 0u) {
    albedo = atlas_texel(cv.b, l).rgb;
    float dx = atlas_h(cv.b, l + ivec2(1, 0)) - atlas_h(cv.b, l - ivec2(1, 0));
    float dy = atlas_h(cv.b, l + ivec2(0, 1)) - atlas_h(cv.b, l - ivec2(0, 1));
    n = normalize(vec3(-dx, dy, 1.0));
    autotile_bevel(n, cv.b, l);
    depth = 0.2;
    emit = 0.0; lr = 1.0;
  }
  o_albedo = vec4(albedo, lr);
  o_normal = vec4(n * 0.5 + 0.5, 1.0 - emit);
  gl_FragDepth = depth;
}
