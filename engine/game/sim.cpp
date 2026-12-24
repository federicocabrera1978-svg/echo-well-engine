#include "game/sim.hpp"

#include "audio/sfx.hpp"
#include "game/hero.hpp"

#include <algorithm>
#include <cmath>

namespace ew::game {
using ew::physics::Vec2;

Sim::Sim(Scene& scene) : scene_(scene) { build(); }

void Sim::build() {
  solid_fn_ = [this](int tx, int ty) { return scene_.solid_tile(tx, ty); };
  world_.clear();
  world_.tile_size = float(ew::map::kTileSize);
  water_.clear();
  ropes_.clear();
  movers_.clear();
  ridden_ = -1;
  held_rope_ = 0;
  held_ = 0;
  climb_acc_ = 0;
  regrab_cd_ = 0;
  grab_flash_ = 0;
  held_r0_ = kRopeRadius;
  finished_ = false;
  finish_t_ = 0;
  ckpt_ = -1;
  deaths_ = 0;
  hp_ = max_hp();
  invuln_ = 0;
  pending_epilogue_ = false;
  pickup_flash_ = 0;
  sfx_ = 0;
  was_in_water_ = false;
  flip_ = ckpt_flip_ = false;
  flips_ = 0;
  abilities_ = 0;
  air_jumps_ = 0;
  double_jump_flash_ = 0;
  double_jump_x_ = 0;
  double_jump_y_ = 0;
  ability_flash_ = 0;
  dash_ticks_ = 0;
  dash_cd_ = 0;
  dash_dir_ = 1;
  dash_charges_ = max_dash_charges();
  dash_flash_ = 0;
  wall_break_flash_ = 0;
  wall_break_x_ = 0;
  wall_break_y_ = 0;
  crystal_break_flash_ = 0;
  crystal_break_x_ = 0;
  crystal_break_y_ = 0;
  timed_left_.assign(scene_.entities().size(), 0.f);
  wall_coyote_ = 0;
  wall_lock_ticks_ = 0;
  wall_sliding_ = false;
  wall_dir_ = 0;
  on_trunk_ = false;
  coyote_ticks_ = 0;
  jump_buf_ = 0;
  squash_x_ = 1.f;
  squash_y_ = 1.f;
  dust_.clear();
  clear_impact_fx();
  boss_burst_ = 0;
  boss_burst_x_ = 0;
  boss_burst_y_ = 0;
  victory_.reset();
  wind_.reset();
  was_grounded_ = false;
  facing_ = 1;
  anim_ = PlayerAnim::Idle;
  anim_frame_ = 0;
  anim_ticks_ = 0;
  air_ticks_ = 0;
  step_cd_ = 2;
  pending_dialog_ = -1;
  pending_epilogue_ = false;
  const Entity* spawn = scene_.find_type("player_spawn");
  const Vec2 p = spawn ? Vec2{spawn->x, spawn->y} : Vec2{16, 16};
  player_ = world_.add_point(p, kPlayerRadius, 1);
  last_pos_ = p;
  for (const auto& r : scene_.map().ropes()) {  // sección ROPE (validada por ewmapc)
    if (r.segments < 1 || r.segments > 256 || !(r.seg_len > 0)) continue;
    const int n = int(r.segments);
    const uint32_t first = world_.add_rope({float(r.x), float(r.y)}, n, r.seg_len, kRopeRadius);
    for (int i = 1; i <= n; ++i) world_.add_collision_pair(player_, first + uint32_t(i));
    ropes_.push_back({first, n, r.seg_len});
  }
  for (const auto& w : scene_.map().water())
    water_.emplace_back(float(w.x), float(w.y), float(w.w), float(w.h), w.stiffness, w.damping);
  const auto ents = scene_.map().entities();
  const auto links = scene_.map().links();
  for (const auto& rec : scene_.map().movers()) {
    if (rec.entity >= ents.size()) continue;
    const auto type = scene_.map().string_at(ents[rec.entity].type_str);
    if (type != "mover" && type != "elevator") continue;
    if (rec.n_wp < 2 || rec.n_wp > ew::map::kMaxMoverWaypoints) continue;
    if (rec.w_tiles < 1 || rec.h_tiles < 1) continue;
    if (!(rec.speed > 0.f)) continue;
    MoverState m;
    m.is_elevator = (type == "elevator");
    m.ent = rec.entity;
    m.w = float(rec.w_tiles * ew::map::kTileSize);
    m.h = float(rec.h_tiles * ew::map::kTileSize);
    m.speed = rec.speed;
    m.pause = rec.pause < 0.f ? 0.f : rec.pause;
    m.tile = rec.tile;
    m.wp.reserve(rec.n_wp);
    for (uint16_t i = 0; i < rec.n_wp; ++i) m.wp.push_back({float(rec.wp_x[i]), float(rec.wp_y[i])});
    m.wp0_x = m.wp[0].x;
    m.wp0_y = m.wp[0].y;
    m.wp1_x = m.wp[1].x;
    m.wp1_y = m.wp[1].y;
    m.x = m.prev_x = m.wp[0].x;
    m.y = m.prev_y = m.wp[0].y;
    m.seg = 0;
    m.dir = 1;
    m.dist = 0;
    m.wait = 0;
    m.elev_target = 0;
    m.elev_at = 0;
    m.elev_wait = 0.f;
    if (m.is_elevator) {
      bool has_link = false;
      for (const auto& l : links) {
        if (l.to_entity == m.ent) { has_link = true; break; }
      }
      scene_.set_active(m.ent, !has_link);
    }
    movers_.push_back(std::move(m));
  }
  rearm_flips();
  bosses_.clear();
  fireballs_.clear();
  imps_.clear();
  bats_.clear();
  crustaceans_.clear();
  elapsed_sec_ = 0.f;
  const auto& es = scene_.entities();
  auto twin_x = [&](float x, float y, float offset) -> float {
    const float rx = x + offset;
    if (rx > 12.f && rx < float(scene_.width_px()) - 12.f && !scene_.solid_px(rx, y - 4.f)) return rx;
    const float lx = x - offset;
    if (lx > 12.f && lx < float(scene_.width_px()) - 12.f && !scene_.solid_px(lx, y - 4.f)) return lx;
    return x;
  };
  for (std::size_t i = 0; i < es.size(); ++i) {
    if (es[i].type == "imp") {
      imps_.push_back({es[i].x, es[i].y, es[i].x, es[i].y, 1, 1, kImpMaxHp, kImpMaxHp, 0.f, false, i, false, 0.f,
                       uint8_t(ImpKind::Imp), 0.f});
      const float x2 = twin_x(es[i].x, es[i].y, 16.f);
      imps_.push_back({x2, es[i].y, x2, es[i].y, -1, -1, kImpMaxHp, kImpMaxHp, 0.f, false, i, false, 0.f,
                       uint8_t(ImpKind::Imp), 0.f});
      continue;
    }
    if (es[i].type == "pepe_ling") {
      imps_.push_back({es[i].x, es[i].y, es[i].x, es[i].y, (i & 1u) ? -1 : 1, (i & 1u) ? -1 : 1,
                       kImpMaxHp, kImpMaxHp, 0.f, false, i, true, float(i % 7) * 0.6f,
                       uint8_t(ImpKind::PepeLing), 0.f});
      continue;
    }
    if (es[i].type == "acid_spitter") {
      imps_.push_back({es[i].x, es[i].y, es[i].x, es[i].y, (i & 1u) ? -1 : 1, (i & 1u) ? -1 : 1,
                       kShooterMaxHp, kShooterMaxHp, 0.f, false, i, false, float(i % 5) * 0.5f,
                       uint8_t(ImpKind::AcidSpitter), 0.9f + float(i % 3) * 0.35f});
      continue;
    }
    if (es[i].type == "gum_thrower") {
      imps_.push_back({es[i].x, es[i].y, es[i].x, es[i].y, (i & 1u) ? -1 : 1, (i & 1u) ? -1 : 1,
                       kShooterMaxHp, kShooterMaxHp, 0.f, false, i, false, float(i % 5) * 0.5f,
                       uint8_t(ImpKind::GumThrower), 1.1f + float(i % 3) * 0.4f});
      continue;
    }
    if (es[i].type == "bat") {
      bats_.push_back({es[i].x, es[i].y, es[i].x, es[i].y, 1, 1, 0.f, 0.f, kBatMaxHp, kBatMaxHp, 0.f, false, i,
                       false, 0.f});
      const float x2 = twin_x(es[i].x, es[i].y, 18.f);
      bats_.push_back({x2, es[i].y, x2, es[i].y, -1, -1, 1.5f, 1.5f, kBatMaxHp, kBatMaxHp, 0.f, false, i,
                       false, 0.f});
      continue;
    }
    if (es[i].type == "pterosaur") {
      bats_.push_back({es[i].x, es[i].y, es[i].x, es[i].y, (i & 1u) ? -1 : 1, (i & 1u) ? -1 : 1,
                       float(i % 5) * 0.8f, float(i % 5) * 0.8f, kPterosaurMaxHp, kPterosaurMaxHp, 0.f, false, i,
                       true, 0.f});
      continue;
    }
    if (es[i].type == "crustacean") {
      crustaceans_.push_back({es[i].x, es[i].y, es[i].x, es[i].y, 1, 1, kCrustaceanMaxHp, kCrustaceanMaxHp, 0.f, false, i});
      const float x2 = twin_x(es[i].x, es[i].y, 20.f);
      crustaceans_.push_back({x2, es[i].y, x2, es[i].y, -1, -1, kCrustaceanMaxHp, kCrustaceanMaxHp, 0.f, false, i});
      continue;
    }
    if (es[i].type != "boss" && es[i].type != "boss_dragon" && es[i].type != "boss_sentinel" &&
        es[i].type != "boss_pepe") continue;
    Boss b;
    b.home_x = es[i].x;
    b.home_y = es[i].y;
    b.ent = i;
    b.dragon = (es[i].type == "boss_dragon");
    b.sentinel = (es[i].type == "boss_sentinel" || es[i].name == "boss_sentinel" || es[i].name == "boss_archivo");
    b.pepe = (es[i].type == "boss_pepe" || es[i].name == "boss_pepe");
    b.subboss = b.pepe;
    b.guardian2 = (es[i].name == "boss_catacomb");
    bosses_.push_back(b);
  }
  reset_bosses(false);
  reset_imps();
  reset_bats();
  reset_crustaceans();
}

void Sim::reset_imps() {
  for (std::size_t idx = 0; idx < imps_.size(); ++idx) {
    auto& im = imps_[idx];
    im.x = im.home_x;
    im.y = im.home_y;
    im.dir = im.init_dir;
    im.hp = im.max_hp;
    im.hurt = 0.f;
    im.defeated = false;
    if (im.kind == uint8_t(ImpKind::AcidSpitter)) im.shoot_cd = 0.9f + float(idx % 3) * 0.35f;
    else if (im.kind == uint8_t(ImpKind::GumThrower)) im.shoot_cd = 1.1f + float(idx % 3) * 0.4f;
    else im.shoot_cd = 0.f;
  }
}

void Sim::reset_bats() {
  for (auto& b : bats_) {
    b.x = b.home_x;
    b.y = b.home_y;
    b.dir = b.init_dir;
    b.t = b.init_t;
    b.hp = b.max_hp;
    b.hurt = 0.f;
    b.defeated = false;
    b.dive = 0.f;
  }
}

void Sim::reset_crustaceans() {
  for (auto& cr : crustaceans_) {
    cr.x = cr.home_x;
    cr.y = cr.home_y;
    cr.dir = cr.init_dir;
    cr.hp = cr.max_hp;
    cr.hurt = 0.f;
    cr.defeated = false;
  }
}

void Sim::reset_bosses(bool keep_defeated) {
  fireballs_.clear();
  arrows_.clear();
  attack_timer_ = 0.f;
  attack_cooldown_ = 0.f;
  for (auto& b : bosses_) {
    if (keep_defeated && b.defeated) continue;
    b.x = b.home_x;
    b.y = b.home_y;
    b.hits = 0;
    b.hurt = 0;
    b.defeated = false;
    b.phase = 0;
    b.t = 0;
    b.dir = -1;
    b.vy = 0;
    b.angle = 0.f;
    b.cycle = 0;
  }
}

bool Sim::bosses_defeated() const {
  for (const auto& b : bosses_)
    if (!b.subboss && !b.defeated) return false;
  return true;
}

void Sim::advance_bosses() {
  auto slope_floor_y = [&](float x, float ref_y) -> float {
    const float top_scan = std::max(16.f, ref_y - 24.f);
    const float bot_scan = float(scene_.height_px()) - 2.f;
    for (float sy = top_scan; sy <= bot_scan; sy += 1.f) {
      if (scene_.solid_px(x, sy) && !scene_.solid_px(x, sy - 1.f)) return sy;
    }
    return ref_y;
  };
  for (auto& b : bosses_) {
    if (b.defeated) continue;
    if (b.hurt > 0) b.hurt = std::max(0.f, b.hurt - kDt);
    const float range = b.dragon ? kDragonRange : (b.sentinel ? kSentinelRange : (b.pepe ? kPepeRange : kBossRange));
    const float lo = b.home_x - range, hi = b.home_x + range;
    auto walk = [&](float v) {
      b.x += float(b.dir) * v * kDt;
      if (b.x > hi) { b.x = hi; b.dir = -1; }
      if (b.x < lo) { b.x = lo; b.dir = 1; }
    };
    b.t += kDt;
    if (b.pepe) {
      // Sub-boss Pepe v2: colision real con paredes/rampas, 2 fases (furia al 50% vida),
      // salto dirigido hacia el jugador, doble rebote en furia y onda de choque al caer.
      const bool enraged = (b.hits >= kPepeHits / 2);
      const float roll_sec = enraged ? kPepeEnragedRollSec : kPepeRollSec;
      const float tell_sec = enraged ? kPepeEnragedTellSec : kPepeTellSec;
      const float half_w = kPepeW * 0.45f;
      auto walk_pepe = [&](float v) {
        const float nx = b.x + float(b.dir) * v * kDt;
        const float probe_x = nx + float(b.dir) * half_w;
        const bool wall_hit =
            scene_.solid_px(probe_x, b.y - 6.f) || scene_.solid_px(probe_x, b.y - 14.f);
        if (wall_hit) {
          b.dir = -b.dir;
        } else {
          b.x = nx;
          if (b.x > hi) { b.x = hi; b.dir = -1; }
          if (b.x < lo) { b.x = lo; b.dir = 1; }
        }
      };

      if (b.phase == 0) {
        // Arrastre peristáltico de babosa: alterna contracción lenta e impulso hacia adelante.
        b.angle += (enraged ? 7.8f : 5.6f) * kDt;
        const float slug_pulse = 0.72f + 0.42f * std::sin(b.angle);
        const float old_y = b.y;
        const float probe_y = slope_floor_y(b.x + float(b.dir) * 5.f, old_y);
        const float slope_factor = (probe_y > old_y + 0.5f) ? 1.38f : ((probe_y < old_y - 0.5f) ? 0.88f : 1.0f);
        const float fury_mult = enraged ? 1.25f : 1.0f;
        const float v = b.speed() * slope_factor * fury_mult * slug_pulse;
        walk_pepe(v);
        b.y = slope_floor_y(b.x, old_y);
        if (b.t >= roll_sec) {
          b.phase = 1;
          b.t = 0.f;
          b.dir = (player().pos.x >= b.x) ? 1 : -1;
        }
      } else if (b.phase == 1) {
        b.angle += (enraged ? 12.f : 8.5f) * kDt;
        if (b.t >= tell_sec) {
          b.phase = 2;
          b.t = 0.f;
          b.dir = (player().pos.x >= b.x) ? 1 : -1;
          b.vy = -(enraged ? kPepeHopSpeed * 1.12f : kPepeHopSpeed);
        }
      } else {
        const float dx = std::fabs(player().pos.x - b.x);
        const float max_jvx = enraged ? 165.f : 135.f;
        const float jump_vx = std::clamp(std::max(b.speed() * 1.55f, dx * 1.3f), 60.f, max_jvx);
        walk_pepe(jump_vx);
        b.vy += 600.f * kDt;
        b.y += b.vy * kDt;
        if (b.vy < 0.f && scene_.solid_px(b.x, b.y - kPepeH)) {
          b.vy = 0.f;
        }
        b.angle += (enraged ? 10.f : 7.5f) * kDt;
        const float floor_y = slope_floor_y(b.x, b.y);
        if (b.vy > 0.f && b.y >= floor_y) {
          b.y = floor_y;
          b.vy = 0.f;
          ++b.cycle;
          wind_.push_impulse(b.x, b.y, float(b.dir) * (enraged ? 3.4f : 2.8f), 40.f, 0.45f);
          // Onda de choque rasante hacia ambos lados al caer.
          const float sw_vx = enraged ? 115.f : 85.f;
          const float sw_life = enraged ? 0.52f : 0.38f;
          if (fireballs_.size() + 2 <= 8) {
            fireballs_.push_back({b.x - 10.f, b.y - 4.f, -sw_vx, 0.f, sw_life});
            fireballs_.push_back({b.x + 10.f, b.y - 4.f, sw_vx, 0.f, sw_life});
          }
          // En fase 2 (furia), encadena un segundo rebote rápido hacia el jugador.
          if (enraged && (b.cycle % 2 == 1)) {
            b.dir = (player().pos.x >= b.x) ? 1 : -1;
            b.vy = -kPepeHopSpeed * 0.78f;
            b.t = 0.f;
          } else {
            b.phase = 0;
            b.t = 0.f;
          }
        }
      }
      continue;
    }
    if (b.sentinel) {
      if (b.phase == 0) {
        walk(b.speed());
        if (b.t >= kSentinelWalkSec) { b.phase = 1; b.t = 0; }
      } else if (b.phase == 1) {
        if (b.t >= kSentinelTellSec) {
          b.dir = (player().pos.x >= b.x) ? 1 : -1;
          b.t = 0;
          if (b.hits >= 1 && (b.cycle % 2 != 0)) {
            b.phase = 3;
          } else {
            b.phase = 2;
            b.vy = -kSentinelHopSpeed;
            const float fy = b.y - kSentinelH * 0.6f;
            if (fireballs_.size() + 3 <= 8) {
              fireballs_.push_back({b.x - 8.f, fy, -70.f, -40.f, 0.45f});
              fireballs_.push_back({b.x, fy, 0.f, -55.f, 0.42f});
              fireballs_.push_back({b.x + 8.f, fy, 70.f, -40.f, 0.45f});
            }
          }
        }
      } else if (b.phase == 2) {
        walk(b.speed() * 1.35f);
        b.vy += 600.f * kDt;
        b.y += b.vy * kDt;
        if (b.y >= b.home_y) {
          b.y = b.home_y;
          b.vy = 0;
          b.phase = 0;
          b.t = 0;
          ++b.cycle;
          wind_.push_impulse(b.x, b.y, float(b.dir) * 2.4f, 30.f, 0.40f);
        }
      } else {
        walk(kSentinelChargeSpeed + float(b.hits) * 12.f);
        if (b.t >= kSentinelChargeSec) {
          b.phase = 0;
          b.t = 0;
          ++b.cycle;
        }
      }
      continue;
    }
    if (!b.dragon) {
      if (b.phase == 0) {
        walk(b.speed());
        if (b.t >= kBossWalkSec) { b.phase = 1; b.t = 0; }
      } else if (b.phase == 1) {
        if (b.t >= kBossTellSec) {
          b.phase = 2;
          b.t = 0;
          b.vy = -kBossHopSpeed;
          // Al saltar, el boss lanza brasas (en arco alto en Nivel 1 herido; dobles laterales en Nivel 2).
          if (b.guardian2 && fireballs_.size() + 2 <= 8) {
            const float fy = b.y - 5.f;
            fireballs_.push_back({b.x - 10.f, fy, -76.f, -18.f, 0.36f});
            fireballs_.push_back({b.x + 10.f, fy, 76.f, -18.f, 0.36f});
          } else if (!b.guardian2 && b.hits >= 1 && fireballs_.size() < 8) {
            fireballs_.push_back({b.x + float(b.dir) * 14.f, b.y - kBossH - 4.f, float(b.dir) * 55.f, -75.f, 0.34f});
          }
        }
      } else {
        walk(std::min(b.speed() * (b.guardian2 ? 1.45f : 1.5f), 105.f));
        b.vy += 600.f * kDt;
        b.y += b.vy * kDt;
        if (b.y >= b.home_y) {
          b.y = b.home_y; b.vy = 0; b.phase = 0; b.t = 0; ++b.cycle;
          wind_.push_impulse(b.x, b.y, float(b.dir) * 2.2f, 28.f, 0.38f);
        }
      }
      continue;
    }
    // Dragón multipatrón: patrulla → aviso → alterna salto con bolas de fuego (par) y embestida rasa (impar).
    if (b.phase == 0) {
      walk(b.speed());
      if (b.t >= kDragonWalkSec) { b.phase = 1; b.t = 0; }
    } else if (b.phase == 1) {
      if (b.t >= kDragonTellSec) {
        b.dir = (player().pos.x >= b.x) ? 1 : -1;
        b.t = 0;
        if ((b.cycle % 2) == 0) {
          b.phase = 2;
          b.vy = -kDragonHopSpeed;
          const float fy = b.y - kDragonH * 0.55f;
          if (fireballs_.size() + 2 <= 8) {
            fireballs_.push_back({b.x - 10.f, fy, -kFireballSpeed, 18.f, kFireballLife});
            fireballs_.push_back({b.x + 10.f, fy, kFireballSpeed, 18.f, kFireballLife});
          }
        } else {
          b.phase = 3;
        }
      }
    } else if (b.phase == 2) {
      walk(b.speed() * 1.45f);
      b.vy += 600.f * kDt;
      b.y += b.vy * kDt;
      if (b.y >= b.home_y) {
        b.y = b.home_y;
        b.vy = 0;
        b.phase = 0;
        b.t = 0;
        ++b.cycle;
        wind_.push_impulse(b.x, b.y, float(b.dir) * 2.8f, 34.f, 0.42f);
      }
    } else {
      walk(kDragonChargeSpeed + float(b.hits) * 10.f);
      if (b.t >= kDragonChargeSec) {
        b.phase = 0;
        b.t = 0;
        ++b.cycle;
      }
    }
  }
  for (std::size_t i = 0; i < fireballs_.size();) {
    auto& fb = fireballs_[i];
    fb.life -= kDt;
    bool dead = (fb.life <= 0.f);
    if (!dead) {
      if (fb.kind == uint8_t(ProjectileKind::GumBall)) {
        // Bola gomosa: gravedad + rebote elástico en pisos y paredes hasta agotar `bounces`.
        fb.vy += 260.f * kDt;
        const float nx = fb.x + fb.vx * kDt;
        if (scene_.solid_px(nx, fb.y)) {
          fb.vx = -fb.vx * 0.85f;
          --fb.bounces;
        } else {
          fb.x = nx;
        }
        const float ny = fb.y + fb.vy * kDt;
        if (scene_.solid_px(fb.x, ny)) {
          fb.vy = -fb.vy * 0.80f;
          if (std::fabs(fb.vy) < 76.f) fb.vy = (fb.vy <= 0.f ? -84.f : 84.f);
          --fb.bounces;
        } else {
          fb.y = ny;
        }
        if (fb.bounces < 0) dead = true;
      } else {
        if (fb.kind == uint8_t(ProjectileKind::Acid)) fb.vy += 170.f * kDt;
        fb.x += fb.vx * kDt;
        fb.y += fb.vy * kDt;
        if (scene_.solid_px(fb.x, fb.y)) dead = true;
      }
    }
    if (dead) {
      fireballs_[i] = fireballs_.back();
      fireballs_.pop_back();
    } else {
      ++i;
    }
  }
}

void Sim::grant_ability(uint32_t mask) { set_abilities(abilities_ | mask); }

void Sim::set_abilities(uint32_t mask) {
  const uint32_t next = mask & kAbilitySaveMask;
  const bool had_dj = has_ability(kAbilityDoubleJump);
  const bool has_dj = (next & kAbilityDoubleJump) != 0;
  const bool had_dash = has_ability(kAbilityDash);
  const bool has_dash = (next & kAbilityDash) != 0;
  abilities_ = next;
  if (!has_dj) air_jumps_ = 0;
  else if (!had_dj) air_jumps_ = 1;
  if (!has_dash) { dash_charges_ = 0; dash_ticks_ = 0; }
  else if (!had_dash) dash_charges_ = max_dash_charges();
  if (!(next & kAbilityWallClimb)) {
    wall_coyote_ = 0;
    wall_lock_ticks_ = 0;
    wall_sliding_ = false;
    wall_dir_ = 0;
  }
}

void Sim::set_gravity_flipped(bool f) {
  flip_ = f;
  if (dash_ticks_ == 0 && !on_trunk_) world_.points()[player_].gscale = f ? -1.f : 1.f;
}

// Orbes al alcance quedan desarmados (no disparan al reaparecer encima); el resto, armados.
void Sim::rearm_flips() {
  const auto& ents = scene_.entities();
  flip_armed_.assign(ents.size(), 0);
  const auto& p = world_.points()[player_].pos;
  for (std::size_t i = 0; i < ents.size(); ++i) {
    if (ents[i].type != "gravity_flip") continue;
    const float dx = ents[i].x - p.x, dy = ents[i].y - p.y;
    flip_armed_[i] = (dx * dx + dy * dy > kFlipReach * kFlipReach) ? 1 : 0;
  }
}

void Sim::check_gravity_flips() {
  const auto& p = player().pos;
  const auto& ents = scene_.entities();
  if (flip_armed_.size() != ents.size()) flip_armed_.assign(ents.size(), 1);
  for (std::size_t i = 0; i < ents.size(); ++i) {
    if (ents[i].type != "gravity_flip") continue;
    const float dx = ents[i].x - p.x, dy = ents[i].y - p.y, d2 = dx * dx + dy * dy;
    if (!flip_armed_[i]) {
      if (d2 > kFlipRearm * kFlipRearm) flip_armed_[i] = 1;
      continue;
    }
    if (d2 > kFlipReach * kFlipReach) continue;
    flip_armed_[i] = 0;
    set_gravity_flipped(!flip_);
    ++flips_;
    // El orbe muestra el sentido actual (active = invertida) para el render.
    for (std::size_t k = 0; k < ents.size(); ++k)
      if (ents[k].type == "gravity_flip") scene_.set_active(k, flip_);
    sfx_ |= 16u;  // kSfxSwitch
    return;
  }
}

void Sim::reset_movers() {
  ridden_ = -1;
  for (auto& m : movers_) {
    if (m.wp.empty()) continue;
    m.x = m.prev_x = m.wp[0].x;
    m.y = m.prev_y = m.wp[0].y;
    m.seg = 0;
    m.dir = 1;
    m.dist = 0;
    m.wait = 0;
    m.elev_at = 0;
    m.elev_target = 0;
    m.elev_wait = 0.f;
  }
}

void Sim::reset() {
  scene_.reset_state();
  build();
}

void Sim::load_state(int checkpoint, bool flipped, const std::vector<uint8_t>& active, uint32_t abilities) {
  reset();
  const auto& ents = scene_.entities();
  uint32_t ab = abilities & kAbilitySaveMask;
  for (std::size_t i = 0; i < ents.size() && i < active.size(); ++i) {
    if (!active[i]) continue;
    scene_.set_active(i, true);
    if (ents[i].type == "door" || ents[i].type == "one_way_door") scene_.entities_mut()[i].anim = 1.f;  // abierta, sin animación
    if (ents[i].type == "ability_double_jump") ab |= kAbilityDoubleJump;
    if (ents[i].type == "ability_dash") ab |= kAbilityDash;
    if (ents[i].type == "ability_wall_climb") ab |= kAbilityWallClimb;
    if (ents[i].type == "ability_reveal") ab |= kAbilityReveal;
    if (ents[i].type == "ability_sky_weapon") ab |= kAbilitySkyWeapon;
  }
  abilities_ = ab;
  for (auto& b : bosses_)
    if (b.ent < active.size() && active[b.ent]) b.defeated = true;
  for (auto& d : scene_.dialogs_mut())
    if (d.once && d.entity < active.size() && active[d.entity]) d.triggered = true;
  ckpt_ = (checkpoint >= 0 && std::size_t(checkpoint) < ents.size() && ents[std::size_t(checkpoint)].type == "checkpoint")
              ? checkpoint : -1;
  ckpt_flip_ = ckpt_ >= 0 && flipped;
  respawn();
  if (bosses_defeated() && !bosses_.empty()) {
    victory_.mark_done();
    boss_burst_ = 0;
  }
  invuln_ = 0;
  pending_epilogue_ = false;
  // Pileta inundada: el nivel queda directo en su destino (sin la subida animada).
  for (int i = 0; i < 4096; ++i) {
    bool moved = false;
    std::vector<float> before;
    for (const auto& w : water_) before.push_back(w.rest_y());
    apply_flood();
    for (std::size_t k = 0; k < water_.size(); ++k) moved = moved || water_[k].rest_y() != before[k];
    if (!moved) break;
  }
  const auto& p = world_.points()[player_].pos;
  scene_.follow(p.x, p.y);  // snap de cámara
}

const Entity* Sim::checkpoint() const {
  if (ckpt_ < 0) return nullptr;
  const auto& e = scene_.entities();
  if (std::size_t(ckpt_) >= e.size()) return nullptr;
  return &e[std::size_t(ckpt_)];
}

void Sim::respawn() {
  if (held_) release();
  reset_timed_switches();  // las palancas temporizadas se apagan al morir / R corto
  const Entity* at = checkpoint();
  if (!at) at = scene_.find_type("player_spawn");
  const Vec2 p = at ? Vec2{at->x, at->y} : Vec2{16, 16};
  auto& pl = world_.points()[player_];
  pl.pos = pl.prev = p;
  pl.force = {};
  pl.grounded = false;
  finished_ = false;
  finish_t_ = 0;
  invuln_ = kRespawnInvuln;
  grab_flash_ = 0;
  double_jump_flash_ = 0;
  dash_ticks_ = 0;
  dash_cd_ = 0;
  dash_flash_ = 0;
  wall_break_flash_ = 0;
  wall_coyote_ = 0;
  wall_lock_ticks_ = 0;
  wall_sliding_ = false;
  wall_dir_ = 0;
  on_trunk_ = false;
  coyote_ticks_ = 0;
  jump_buf_ = 0;
  squash_x_ = 1.f;
  squash_y_ = 1.f;
  dust_.clear();
  clear_impact_fx();
  boss_burst_ = 0;
  regrab_cd_ = 0;
  climb_acc_ = 0;
  anim_ = PlayerAnim::Idle;
  anim_frame_ = 0;
  anim_ticks_ = 0;
  air_ticks_ = 0;
  step_cd_ = 2;
  was_grounded_ = false;
  last_pos_ = p;
  wind_.reset();
  pending_dialog_ = -1;
  air_jumps_ = has_ability(kAbilityDoubleJump) ? 1 : 0;
  dash_charges_ = max_dash_charges();
  hp_ = max_hp();
  reset_movers();
  reset_bosses(true);  // el boss se cura y vuelve a su lugar (si ya estaba vencido, queda así)
  if (bosses_defeated() && !bosses_.empty()) victory_.mark_done();
  else victory_.reset();
  reset_imps();        // los enemigos menores vuelven al reaparecer
  reset_bats();
  reset_crustaceans();
  set_gravity_flipped(ckpt_flip_);  // la gravedad vuelve a la del checkpoint (spawn = normal)
  for (std::size_t k = 0; k < scene_.entities().size(); ++k)
    if (scene_.entities()[k].type == "gravity_flip") scene_.set_active(k, flip_);
  rearm_flips();
  scene_.follow(p.x, p.y, 0.f);
}

bool Sim::teleport_to_sanctuary(float x, float y, int ckpt_ent_idx) {
  if (finished_ || victory_.active()) return false;
  if (held_) release();
  reset_timed_switches();
  auto& pl = world_.points()[player_];
  pl.pos = pl.prev = {x, y};
  pl.force = {};
  pl.grounded = false;
  invuln_ = 30;
  grab_flash_ = 0;
  double_jump_flash_ = 0;
  dash_ticks_ = 0;
  dash_cd_ = 0;
  dash_flash_ = 0;
  wall_break_flash_ = 0;
  wall_coyote_ = 0;
  wall_lock_ticks_ = 0;
  wall_sliding_ = false;
  wall_dir_ = 0;
  on_trunk_ = false;
  coyote_ticks_ = 0;
  jump_buf_ = 0;
  ridden_ = -1;
  squash_x_ = 1.f;
  squash_y_ = 1.f;
  dust_.clear();
  clear_impact_fx();
  anim_ = PlayerAnim::Idle;
  anim_frame_ = 0;
  anim_ticks_ = 0;
  air_ticks_ = 0;
  last_pos_ = {x, y};
  pending_dialog_ = -1;
  air_jumps_ = has_ability(kAbilityDoubleJump) ? 1 : 0;
  dash_charges_ = max_dash_charges();
  hp_ = max_hp();
  set_gravity_flipped(false);
  for (std::size_t k = 0; k < scene_.entities().size(); ++k)
    if (scene_.entities()[k].type == "gravity_flip") scene_.set_active(k, false);
  rearm_flips();
  if (ckpt_ent_idx >= 0 && std::size_t(ckpt_ent_idx) < scene_.entities().size() &&
      scene_.entities()[std::size_t(ckpt_ent_idx)].type == "checkpoint") {
    ckpt_ = ckpt_ent_idx;
    ckpt_flip_ = false;
    scene_.set_active(std::size_t(ckpt_ent_idx), true);
  }
  scene_.follow(x, y, 0.f);
  sfx_ |= ew::audio::kSfxWarp;
  return true;
}

void Sim::take_hit(float src_x, float src_y, bool allow_survive) {
  (void)src_y;
  if (invuln_ > 0 || finished_) return;
  if (hp_ > 1 && allow_survive) {
    --hp_;
    invuln_ = kHitInvulnFrames;
    sfx_ |= ew::audio::kSfxHit;
    if (held_) release();
    on_trunk_ = false;
    dash_ticks_ = 0;
    coyote_ticks_ = 0;
    jump_buf_ = 0;
    auto& pl = world_.points()[player_];
    pl.gscale = flip_ ? -1.f : 1.f;
    const float push = (pl.pos.x >= src_x ? 1.f : -1.f);
    pl.set_velocity({push * 85.f * kDt, -down() * 145.f * kDt});
    trigger_impact(kHitstopEnemyFrames, kShakeHitAmp, 10);
    return;
  }
  kill();
}

void Sim::kill() {
  if (invuln_ > 0 || finished_) return;
  ++deaths_;
  sfx_ |= 2u;  // kSfxDie
  respawn();
}

bool Sim::player_in_water() const {
  const auto& p = player();
  for (const auto& w : water_)
    if (w.contains(p.pos.x, p.pos.y + p.radius)) return true;
  return false;
}

SurfaceKind Sim::surface_under_feet() const {
  if (player_in_water()) return SurfaceKind::Water;
  if (ridden_ >= 0) return SurfaceKind::Metal;
  const auto& pl = player();
  const float ts = float(ew::map::kTileSize);
  const int tx = int(std::floor(pl.pos.x / ts));
  const int ty = int(std::floor((pl.pos.y + down() * (kPlayerRadius + 2.f)) / ts));
  const uint16_t vis_raw = scene_.tile(tx, ty, ew::map::Layer::VIS);
  const uint16_t vis_fam = vis_raw >= 16 ? (vis_raw / 16) : vis_raw;
  const uint16_t col_tile = scene_.tile(tx, ty, ew::map::Layer::COL);
  using BT = ew::map::BackdropTheme;
  const auto theme = static_cast<BT>(scene_.backdrop(scene_.chunk_x(), scene_.chunk_y()).theme);
  if (vis_fam == 6 || col_tile == 6 || theme == BT::Engranajes) return SurfaceKind::Metal;
  if (vis_fam == 2 || vis_fam == 3 ||
      (vis_fam <= 1 && (theme == BT::Pozo || theme == BT::Raices || theme == BT::Nido)))
    return SurfaceKind::Moss;
  return SurfaceKind::Stone;
}

bool Sim::can_climb_trunk() {
  const auto& p = player();
  const float ts = float(ew::map::kTileSize);
  auto is_climb = [&](float x, float y) {
    const int tx = int(std::floor(x / ts));
    const int ty = int(std::floor(y / ts));
    return scene_.tile(tx, ty, ew::map::Layer::META) == kMetaClimb;
  };
  return is_climb(p.pos.x, p.pos.y) || is_climb(p.pos.x - 3.f, p.pos.y) ||
         is_climb(p.pos.x + 3.f, p.pos.y) || is_climb(p.pos.x, p.pos.y + kPlayerRadius + 1.f);
}

void Sim::grab(int rope, int node, bool flash) {
  on_trunk_ = false;
  held_rope_ = rope;
  held_ = node;
  climb_acc_ = 0;
  if (flash) grab_flash_ = kGrabFlashFrames;
  auto& pts = world_.points();
  auto& nd = pts[held_index()];
  held_r0_ = nd.radius;
  nd.inv_mass = kHeldInvMass;
  nd.radius = kPlayerRadius;  // el player viaja en el nodo: misma colisión contra tiles
  world_.set_pairs_enabled(player_, false);
}

void Sim::release() {
  if (!held_) return;
  auto& nd = world_.points()[held_index()];
  nd.inv_mass = 1;
  nd.radius = held_r0_;
  world_.set_pairs_enabled(player_, true);
  held_ = 0;
  regrab_cd_ = 12;
}

void Sim::step(const Input& in) {
  if (in.restart_full) { reset(); return; }
  if (in.restart) { respawn(); return; }
  {
    const auto& pl0 = world_.points()[player_];
    if (pl0.pos.x != last_pos_.x || pl0.pos.y != last_pos_.y || pl0.grounded != was_grounded_) {
      coyote_ticks_ = 0;
      jump_buf_ = 0;
      hitstop_ticks_ = 0;
    }
  }
  step_shake();
  victory_.step(kDt);
  wind_.step(kDt);
  boss_burst_ = victory_.in_defeat_anim() ? std::max(1, int(std::ceil(victory_.anim_remaining() / kDt))) : 0;
  if (hitstop_ticks_ > 0 && !finished_) {
    --hitstop_ticks_;
    if (in.jump) jump_buf_ = kJumpBufferFrames;
    step_game_feel();
    return;
  }
  if (invuln_ > 0) --invuln_;
  if (finished_) {
    finish_t_ = std::min(1.f, finish_t_ + kDt / kFinishFadeSec);
    apply_flood();
    for (auto& w : water_) { w.interact(world_); w.step(); }
    advance_movers();
    advance_bosses();
    world_.step(kDt, solid_fn_);
    collide_movers();
    const auto& p = world_.points()[player_];
    scene_.follow(p.pos.x, p.pos.y, kDt);
    scene_.tick(kDt);
    step_game_feel();
    update_player_anim({});
    was_grounded_ = p.grounded;
    last_pos_ = p.pos;
    return;
  }
  step_game_feel();
  auto& pts = world_.points();
  if (regrab_cd_ > 0) --regrab_cd_;
  if (grab_flash_ > 0) --grab_flash_;
  if (pickup_flash_ > 0) --pickup_flash_;
  if (double_jump_flash_ > 0) --double_jump_flash_;
  if (ability_flash_ > 0) --ability_flash_;
  if (dash_cd_ > 0) --dash_cd_;
  if (dash_flash_ > 0) --dash_flash_;
  if (wall_break_flash_ > 0) --wall_break_flash_;
  if (crystal_break_flash_ > 0) --crystal_break_flash_;
  if (dash_ticks_ > 0) {
    --dash_ticks_;
    if (dash_ticks_ == 0) {
      pts[player_].gscale = flip_ ? -1.f : 1.f;
      Vec2 dv = pts[player_].velocity();
      dv.x = std::clamp(dv.x, -kWalkSpeed * kDt, kWalkSpeed * kDt);
      pts[player_].set_velocity(dv);
    }
  }
  // Agarrar: nodo más cercano dentro de kGrabRange.
  if (in.grab && !held_ && regrab_cd_ == 0 && dash_ticks_ == 0) {
    int best = 0, best_r = 0;
    float bd = kGrabRange + 1e-3f;
    for (int r = 0; r < rope_count(); ++r)
      for (int i = 1; i <= ropes_[std::size_t(r)].n; ++i) {
        const float d = ew::physics::length(pts[ropes_[std::size_t(r)].first + uint32_t(i)].pos - pts[player_].pos);
        if (d < bd) { bd = d; best = i; best_r = r; }
      }
    if (best) grab(best_r, best);
  } else if (in.grab && held_) {
    release();
  }

  bool rope_jumped = false;
  if (held_) {
    // Colgado: recarga doble salto y embestida; ←/→ empujan el nodo, ↑/↓ trepan, saltar o dash sueltan.
    coyote_ticks_ = 0;
    jump_buf_ = 0;
    if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
    if (has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
    auto& node = pts[held_index()];
    node.force += Vec2{std::clamp(in.move_x, -1.f, 1.f) * kSwingForce / kHeldInvMass, 0};
    const float seg = ropes_[std::size_t(held_rope_)].seg;
    const int rn = ropes_[std::size_t(held_rope_)].n, hr = held_rope_;
    climb_acc_ += std::clamp(in.climb, -1.f, 1.f) * kClimbSpeed * kDt;
    if (climb_acc_ <= -seg && held_ > 1) { climb_acc_ = 0; int n = held_ - 1; release(); regrab_cd_ = 0; grab(hr, n, false); }
    else if (climb_acc_ >= seg && held_ < rn) { climb_acc_ = 0; int n = held_ + 1; release(); regrab_cd_ = 0; grab(hr, n, false); }
    else climb_acc_ = std::clamp(climb_acc_, -seg, seg);
    if (in.dash && has_ability(kAbilityDash) && dash_ticks_ == 0 && dash_cd_ == 0 && dash_charges_ > 0) {
      release();
    } else if (in.jump) {
      const Vec2 v = pts[held_index()].velocity();
      release();
      const float d = down();  // el salto empuja contra la gravedad del player
      const float vy = d > 0 ? std::min(v.y, 0.f) : std::max(v.y, 0.f);
      pts[player_].set_velocity({v.x * 1.2f, vy - d * kJumpSpeed * 0.8f * kDt});
      sfx_ |= 1u;  // kSfxJump
      rope_jumped = true;
    }
  }

  auto& pl = pts[player_];
  if (!held_) {
    // Interacción (switch / diálogo / puerta unidireccional / ascensor) tiene prioridad sobre el Dash.
    bool interacted = false;
    if (in.interact) {
      const int sw = scene_.interact(pl.pos.x, pl.pos.y);
      if (sw >= 0) {
        sfx_ |= ew::audio::kSfxSwitch;
        if (scene_.entities()[std::size_t(sw)].type == "timed_switch")  // arranca/reinicia la cuenta
          timed_left_[std::size_t(sw)] = kTimedSwitchSec;
        interacted = true;
      } else if (const int dlg = nearby_interact_dialog(); dlg >= 0) {
        auto& d = scene_.dialogs_mut()[std::size_t(dlg)];
        d.triggered = true;
        const auto& ent = scene_.entities()[d.entity];
        if (ent.type == "npc" || ent.type == "lore") scene_.set_active(d.entity, true);
        pending_dialog_ = dlg;
        sfx_ |= ew::audio::kSfxSwitch;
        interacted = true;
      } else if (const int ow = scene_.try_open_one_way(pl.pos.x, pl.pos.y, false); ow >= 0) {
        sfx_ |= ew::audio::kSfxSwitch;
        interacted = true;
      } else if (ow == -2) {
        sfx_ |= ew::audio::kSfxHit;
        interacted = true;
      } else if (call_elevator(pl.pos.x, pl.pos.y)) {
        sfx_ |= ew::audio::kSfxSwitch;
        interacted = true;
      }
    }
    if (in.dash && !interacted && has_ability(kAbilityDash) && dash_ticks_ == 0 && dash_cd_ == 0 && dash_charges_ > 0) {
      on_trunk_ = false;
      dash_dir_ = std::fabs(in.move_x) > 0.1f ? (in.move_x > 0.f ? 1 : -1) : facing_;
      facing_ = dash_dir_;
      dash_ticks_ = dash_upgraded() ? kDashUpgradedFrames : kDashFrames;
      dash_cd_ = dash_upgraded() ? kDashUpgradedCooldown : kDashCooldownFrames;
      --dash_charges_;
      dash_flash_ = kDashFlashFrames;
      coyote_ticks_ = 0;
      jump_buf_ = 0;
      squash_x_ = 1.24f;
      squash_y_ = 0.80f;
      sfx_ |= 256u;  // kSfxDash
    }

    if (dash_ticks_ > 0) {
      wall_sliding_ = false;
      wall_coyote_ = 0;
      wall_lock_ticks_ = 0;
      wall_dir_ = 0;
      break_walls_on_dash();
      const bool up = dash_upgraded();
      const float j = float((dash_ticks_ % 3) - 1);
      spawn_dust(pl.pos.x - float(dash_dir_) * kPlayerRadius, pl.pos.y + j * 1.5f,
                 -float(dash_dir_) * 24.f, j * 8.f, 0.20f, 1.5f,
                 up ? 0.55f : 1.0f, up ? 0.96f : 0.58f, up ? 1.0f : 0.22f);
      pl.gscale = 0.f;
      pl.set_velocity({float(dash_dir_) * kDashSpeed * kDt, 0.f});
    } else {
      const bool near_trunk = can_climb_trunk();
      if (on_trunk_ && !near_trunk) {
        on_trunk_ = false;
        pl.gscale = flip_ ? -1.f : 1.f;
      }
      if (!on_trunk_ && near_trunk &&
          (in.climb < -0.1f || (in.climb > 0.1f && !pl.grounded))) {
        on_trunk_ = true;
        wall_sliding_ = false;
        wall_coyote_ = 0;
        wall_dir_ = 0;
        coyote_ticks_ = 0;
        jump_buf_ = 0;
      }
      if (on_trunk_) {
        if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
        if (has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
        wall_sliding_ = false;
        wall_coyote_ = 0;
        wall_dir_ = 0;
        coyote_ticks_ = 0;
        jump_buf_ = 0;
        if (in.jump && !rope_jumped) {
          on_trunk_ = false;
          pl.gscale = flip_ ? -1.f : 1.f;
          Vec2 v = pl.velocity();
          v.x = std::clamp(in.move_x, -1.f, 1.f) * hero_walk_speed() * kDt;
          v.y = -down() * kJumpSpeed * kDt;
          pl.set_velocity(v);
          squash_x_ = 0.82f;
          squash_y_ = 1.22f;
          sfx_ |= 1u;  // kSfxJump
        } else {
          const int tx_b = int(std::floor(pl.pos.x / float(ew::map::kTileSize)));
          const int ty_b = int(std::floor((pl.pos.y + kPlayerRadius + 2.f) / float(ew::map::kTileSize)));
          const bool trunk_below = scene_.tile(tx_b, ty_b, ew::map::Layer::META) == kMetaClimb;
          if (pl.grounded && in.climb > 0.1f && !trunk_below) {
            on_trunk_ = false;
            pl.gscale = flip_ ? -1.f : 1.f;
          } else {
            pl.gscale = 0.f;
            const float vx = std::clamp(in.move_x, -1.f, 1.f) * (hero_walk_speed() * 0.75f) * kDt;
            const float vy = std::clamp(in.climb, -1.f, 1.f) * kTreeClimbSpeed * kDt;
            pl.set_velocity({vx, vy});
          }
        }
      } else {
      pl.gscale = flip_ ? -1.f : 1.f;
      // Control normal: caminar, salto apoyado, coyote time, jump buffer, wall-jump o doble salto.
      Vec2 v = pl.velocity();
      const float target = std::clamp(in.move_x, -1.f, 1.f) * hero_walk_speed() * kDt;
      float air_blend = 0.15f;
      if (wall_lock_ticks_ > 0) {
        --wall_lock_ticks_;
        air_blend = 0.08f;
      }
      v.x += (target - v.x) * (pl.grounded ? 0.5f : air_blend);
      const bool swim = player_in_water();
      if (pl.grounded || swim) {
        if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
        if (has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
        wall_lock_ticks_ = 0;
      }
      if (pl.grounded) {
        coyote_ticks_ = hero_coyote_frames();
      } else if (swim) {
        coyote_ticks_ = 0;
      } else if (coyote_ticks_ > 0) {
        --coyote_ticks_;
      }
      wall_sliding_ = false;
      if (!pl.grounded && !swim && has_ability(kAbilityWallClimb)) {
        const bool wall_l = scene_.solid_px(pl.pos.x - kPlayerRadius - 1.f, pl.pos.y);
        const bool wall_r = scene_.solid_px(pl.pos.x + kPlayerRadius + 1.f, pl.pos.y);
        int active_wall = 0;
        if (wall_l && in.move_x < -0.1f) active_wall = -1;
        else if (wall_r && in.move_x > 0.1f) active_wall = 1;
        if (active_wall != 0) {
          wall_dir_ = active_wall;
          wall_coyote_ = kWallCoyoteFrames;
        } else if (wall_l) {
          wall_dir_ = -1;
          wall_coyote_ = kWallCoyoteFrames;
        } else if (wall_r) {
          wall_dir_ = 1;
          wall_coyote_ = kWallCoyoteFrames;
        } else if (wall_coyote_ > 0) {
          --wall_coyote_;
          if (wall_coyote_ == 0) wall_dir_ = 0;
        }
        if (active_wall != 0 && v.y * down() > 0.f) {
          const float max_fall = hero_wall_slide_speed() * kDt;
          if (v.y * down() >= max_fall - 1e-4f) {
            v.y = down() * max_fall;
            pl.force.y -= down() * world_.gravity.y;
          }
          wall_sliding_ = true;
          facing_ = -active_wall;
        }
      } else {
        wall_coyote_ = 0;
        wall_dir_ = 0;
      }
      const bool want_jump = (in.jump && !rope_jumped) || (jump_buf_ > 0 && (pl.grounded || swim));
      bool set_jump_buf = false;
      if (want_jump) {
        if (pl.grounded || swim || coyote_ticks_ > 0) {
          v.y = -down() * kJumpSpeed * (swim ? hero_water_jump_factor() : 1.f) * kDt;
          coyote_ticks_ = 0;
          jump_buf_ = 0;
          squash_x_ = 0.82f;
          squash_y_ = 1.22f;
          const float fy = pl.pos.y + down() * kPlayerRadius;
          for (int k = -1; k <= 1; ++k) {
            spawn_dust(pl.pos.x + float(k) * 2.f, fy, float(k) * 18.f,
                       -down() * (14.f + (k == 0 ? 8.f : 0.f)), 0.22f, 1.3f,
                       swim ? 0.72f : 0.80f, swim ? 0.90f : 0.76f, swim ? 1.0f : 0.68f);
          }
          sfx_ |= 1u;  // kSfxJump (audio/sfx.hpp)
        } else if (has_ability(kAbilityWallClimb) && wall_coyote_ > 0 && wall_dir_ != 0) {
          const int wd = wall_dir_;
          v.x = -float(wd) * kWallJumpVx * kDt;
          v.y = -down() * kWallJumpVy * kDt;
          facing_ = -wd;
          wall_dir_ = 0;
          wall_coyote_ = 0;
          wall_lock_ticks_ = kWallLockFrames;
          wall_sliding_ = false;
          coyote_ticks_ = 0;
          jump_buf_ = 0;
          squash_x_ = 0.82f;
          squash_y_ = 1.22f;
          for (int k = -1; k <= 1; ++k) {
            spawn_dust(pl.pos.x + float(wd) * kPlayerRadius, pl.pos.y + float(k) * 2.f,
                       -float(wd) * (22.f + float(std::abs(k)) * 8.f), -down() * (10.f - float(k) * 8.f),
                       0.24f, 1.3f, 0.55f, 0.92f, 0.68f);
          }
          pl.force.y = 0.f;
          double_jump_flash_ = kDoubleJumpFlashFrames;
          double_jump_x_ = pl.pos.x;
          double_jump_y_ = pl.pos.y;
          sfx_ |= 1u;  // kSfxJump
        } else if (has_ability(kAbilityDoubleJump) && air_jumps_ > 0) {
          --air_jumps_;
          v.y = -down() * kDoubleJumpSpeed * kDt;
          jump_buf_ = 0;
          squash_x_ = 0.84f;
          squash_y_ = 1.18f;
          const float fy = pl.pos.y + down() * kPlayerRadius;
          for (int k = -1; k <= 1; ++k) {
            spawn_dust(pl.pos.x + float(k) * 2.5f, fy, float(k) * 26.f,
                       down() * (12.f + (k == 0 ? 6.f : 0.f)), 0.25f, 1.4f, 0.45f, 0.92f, 1.0f);
          }
          double_jump_flash_ = kDoubleJumpFlashFrames;
          double_jump_x_ = pl.pos.x;
          double_jump_y_ = fy;
          sfx_ |= 1u;  // kSfxJump
        } else if (in.jump && !rope_jumped) {
          jump_buf_ = kJumpBufferFrames;
          set_jump_buf = true;
        }
      }
      if (!set_jump_buf && jump_buf_ > 0) --jump_buf_;
      pl.set_velocity(v);
      }
    }
  }
  if (scene_.try_open_one_way(pts[player_].pos.x, pts[player_].pos.y, true) >= 0) {
    sfx_ |= ew::audio::kSfxSwitch;
  }
  apply_flood();
  elapsed_sec_ += kDt;
  if (attack_cooldown_ > 0.f) attack_cooldown_ = std::max(0.f, attack_cooldown_ - kDt);
  if (attack_timer_ > 0.f) attack_timer_ = std::max(0.f, attack_timer_ - kDt);
  if (in.attack && (has_ability(kAbilityWeapon) || has_ability(kAbilitySkyWeapon)) &&
      attack_cooldown_ <= 0.f && !held_) {
    const auto& pl_atk = world_.points()[player_];
    const bool has_sky = has_ability(kAbilitySkyWeapon);
    const bool has_base = has_ability(kAbilityWeapon);
    const WeaponKind wk = weapon_kind();
    if (has_base) {
      if (wk == WeaponKind::Sword) {
        attack_timer_ = 0.18f;
        attack_cooldown_ = 0.26f;
        attack_dir_ = facing_;
        sfx_ |= 1024u;
      } else if (wk == WeaponKind::Axe) {
        attack_timer_ = 0.24f;
        attack_cooldown_ = 0.44f;
        attack_dir_ = facing_;
        sfx_ |= 1024u;
      } else if (wk == WeaponKind::Bow && arrows_.size() < 4) {
        arrows_.push_back({pl_atk.pos.x + float(facing_) * 6.f, pl_atk.pos.y - 2.f,
                           float(facing_) * (has_sky ? 265.f : 240.f), has_sky ? -6.f : -18.f,
                           has_sky ? 0.85f : 0.65f, facing_, has_sky});
        attack_cooldown_ = 0.28f;
        sfx_ |= 16u;
      }
      // Con Lanza Solar desbloqueada, los héroes melee también disparan un orbe solar al atacar.
      if (has_sky && wk != WeaponKind::Bow && arrows_.size() < 4) {
        arrows_.push_back({pl_atk.pos.x + float(facing_) * 8.f, pl_atk.pos.y - 3.f,
                           float(facing_) * 255.f, 0.f, 0.85f, facing_, true});
      }
    } else if (has_sky && arrows_.size() < 4) {
      // Lanza Solar independiente: dispara orbes energéticos de largo alcance sin requerir sub-boss.
      arrows_.push_back({pl_atk.pos.x + float(facing_) * 8.f, pl_atk.pos.y - 3.f,
                         float(facing_) * 260.f, 0.f, 0.85f, facing_, true});
      attack_cooldown_ = 0.30f;
      sfx_ |= 16u;
    }
  }
  for (auto& w : water_) { w.interact(world_); w.step(); }
  advance_movers();
  advance_bosses();
  advance_imps();
  advance_bats();
  advance_crustaceans();
  advance_weapons();
  carry_player();
  if (wind_.enabled()) {
    for (int r = 0; r < rope_count(); ++r) {
      const int n = ropes_[std::size_t(r)].n;
      const uint32_t first = ropes_[std::size_t(r)].first;
      for (int i = 1; i <= n; ++i) {
        if (held_ && held_rope_ == r && i == held_) continue;
        auto& pt = pts[first + uint32_t(i)];
        if (pt.inv_mass > 0.f) pt.force.x += wind_.sample_at(pt.pos.x, pt.pos.y, 1u) * 24.f;
      }
    }
  }
  const bool pre_step_falling = world_.points()[player_].velocity().y * down() > 0.f;
  const float pre_step_vy = world_.points()[player_].velocity().y;
  if (!held_ && dash_ticks_ == 0 && pre_step_falling)
    break_crystals_on_fall(world_.points()[player_].pos, pre_step_vy);  // pisotón: antes de resolver la colisión
  world_.step(kDt, solid_fn_);
  if (held_) {  // el player viaja pegado al nodo (hereda su velocidad)
    const auto& node = world_.points()[held_index()];
    auto& p = world_.points()[player_];
    p.pos = node.pos;
    p.prev = node.prev;
    p.grounded = false;
  }
  collide_movers();
  if (held_) {  // re-sync si un mover empujó el nodo agarrado
    const auto& node = world_.points()[held_index()];
    auto& p = world_.points()[player_];
    p.pos = node.pos;
    p.prev = node.prev;
    p.grounded = false;
  }
  if (!held_ && world_.points()[player_].grounded) {
    if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
    if (dash_ticks_ == 0 && has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
  }
  scene_.follow(world_.points()[player_].pos.x, world_.points()[player_].pos.y, kDt);
  scene_.tick(kDt);
  advance_timed_switches();
  const bool in_w = player_in_water();
  if (in_w && !was_in_water_) sfx_ |= 32u;  // kSfxSplash
  if (in_w && !held_) {
    if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
    if (dash_ticks_ == 0 && has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
  }
  was_in_water_ = in_w;
  if (world_.points()[player_].grounded || in_w || held_ || dash_ticks_ > 0) {
    wall_sliding_ = false;
    wall_coyote_ = 0;
    wall_lock_ticks_ = 0;
    wall_dir_ = 0;
  } else if (wall_sliding_) {
    auto& p = world_.points()[player_];
    Vec2 pv = p.velocity();
    const float max_fall = hero_wall_slide_speed() * kDt;
    if (pv.y * down() > max_fall) {
      pv.y = down() * max_fall;
      p.set_velocity(pv);
    }
  }
  check_gravity_flips();
  check_checkpoints();
  check_collectibles();
  check_abilities();
  reveal_blocks();
  check_dialogs_proximity();
  collide_bosses();
  collide_imps();
  collide_bats();
  collide_crustaceans(pre_step_vy);
  check_hazards();
  check_goal();
  update_player_anim(in);
  {
    const auto& p = world_.points()[player_];
    if (p.grounded && !held_ && dash_ticks_ == 0 && !finished_ && std::fabs(in.move_x) > 0.1f) {
      if (--step_cd_ <= 0) {
        switch (surface_under_feet()) {
          case SurfaceKind::Stone: sfx_ |= ew::audio::kSfxStepStone; break;
          case SurfaceKind::Moss:  sfx_ |= ew::audio::kSfxStepMoss;  break;
          case SurfaceKind::Metal: sfx_ |= ew::audio::kSfxStepMetal; break;
          case SurfaceKind::Water: sfx_ |= ew::audio::kSfxStepWater; break;
        }
        step_cd_ = 14;
      }
    } else {
      step_cd_ = 2;
    }
    if (!was_grounded_ && p.grounded && !in_w) {
      squash_x_ = 1.26f;
      squash_y_ = 0.76f;
      const float fy = p.pos.y + down() * kPlayerRadius;
      for (int k = 0; k < 4; ++k) {
        const float dir = (k % 2 == 0) ? -1.f : 1.f;
        const float spd = (k < 2) ? 28.f : 16.f;
        const float vy = (k < 2) ? 14.f : 22.f;
        spawn_dust(p.pos.x + dir * 2.f, fy, dir * spd, -down() * vy, 0.26f, 1.5f, 0.78f, 0.74f, 0.66f);
      }
    }
    if (wind_.enabled()) {
      if (p.grounded || air_ticks_ < 6) {
        wind_.set_wake(p.pos.x, p.pos.y + down() * kPlayerRadius, (p.pos.x - p.prev.x) / kDt);
      } else {
        wind_.clear_wake();
      }
      if (!was_grounded_ && p.grounded) {
        wind_.push_impulse(p.pos.x, p.pos.y + down() * kPlayerRadius,
                           (p.pos.x >= p.prev.x ? 1.f : -1.f) * 2.2f, 24.f, 0.38f);
      }
      if (dash_ticks_ > 0) {
        wind_.push_impulse(p.pos.x, p.pos.y, float(dash_dir_) * 3.8f, 30.f, 0.25f);
      }
      if (wall_sliding_ && wall_dir_ != 0) {
        wind_.push_impulse(p.pos.x + float(wall_dir_) * kPlayerRadius, p.pos.y,
                           -float(wall_dir_) * 0.9f, 18.f, 0.18f);
      }
    }
    was_grounded_ = p.grounded;
    last_pos_ = p.pos;
  }
}

void Sim::spawn_dust(float x, float y, float vx, float vy, float life, float radius,
                     float r, float g, float b) {
  if (dust_.size() >= kMaxDust) dust_.erase(dust_.begin());
  dust_.push_back({x, y, vx, vy, life, life, radius, r, g, b});
}

void Sim::step_game_feel() {
  squash_x_ += (1.f - squash_x_) * 0.24f;
  if (std::fabs(squash_x_ - 1.f) < 0.01f) squash_x_ = 1.f;
  squash_y_ += (1.f - squash_y_) * 0.24f;
  if (std::fabs(squash_y_ - 1.f) < 0.01f) squash_y_ = 1.f;
  for (std::size_t i = 0; i < dust_.size();) {
    auto& pt = dust_[i];
    pt.x += pt.vx * kDt;
    pt.y += pt.vy * kDt;
    pt.vx *= 0.90f;
    pt.life -= kDt;
    if (pt.life <= 0.f) {
      dust_[i] = dust_.back();
      dust_.pop_back();
    } else {
      ++i;
    }
  }
}

namespace {
void eval_shake_offset(int ticks, int max_ticks, float amp, float& sx, float& sy) {
  const float t = float(ticks) / float(std::max(max_ticks, 1));
  const float phase = float(ticks) * 2.3f;
  sx = std::round(std::sin(phase) * amp * t);
  sy = std::round(std::cos(phase * 1.4f) * amp * t * 0.8f);
}
}  // namespace

void Sim::clear_impact_fx() {
  hitstop_ticks_ = 0;
  shake_ticks_ = 0;
  shake_max_ = 0;
  shake_amp_ = 0.f;
  shake_x_ = 0.f;
  shake_y_ = 0.f;
}

void Sim::set_impact_fx_enabled(bool e) {
  impact_fx_ = e;
  if (!e) clear_impact_fx();
}

void Sim::trigger_impact(int hitstop_frames, float shake_amp, int shake_frames) {
  if (!impact_fx_) return;
  hitstop_ticks_ = std::max(hitstop_ticks_, hitstop_frames);
  shake_ticks_ = std::max(shake_ticks_, shake_frames);
  shake_max_ = std::max(shake_max_, shake_frames);
  shake_amp_ = std::max(shake_amp_, shake_amp);
  if (shake_ticks_ > 0) eval_shake_offset(shake_ticks_, shake_max_, shake_amp_, shake_x_, shake_y_);
}

void Sim::step_shake() {
  if (!impact_fx_ || shake_ticks_ <= 0) {
    shake_ticks_ = 0;
    shake_max_ = 0;
    shake_amp_ = 0.f;
    shake_x_ = 0.f;
    shake_y_ = 0.f;
    return;
  }
  eval_shake_offset(shake_ticks_, shake_max_, shake_amp_, shake_x_, shake_y_);
  if (--shake_ticks_ <= 0) {
    shake_ticks_ = 0;
    shake_max_ = 0;
    shake_amp_ = 0.f;
  }
}

void Sim::update_player_anim(const Input& in) {
  if (!wall_sliding_ && wall_lock_ticks_ == 0) {
    if (in.move_x > 0.05f) facing_ = 1;
    else if (in.move_x < -0.05f) facing_ = -1;
  }

  const bool gr = player().grounded;
  air_ticks_ = (gr || on_rope() || on_trunk_ || player_in_water()) ? 0 : (air_ticks_ + 1);
  const float vy_rel = player().velocity().y * down();
  const bool in_air_anim = !gr && (anim_ == PlayerAnim::Jump || anim_ == PlayerAnim::DoubleJump ||
                                   std::fabs(vy_rel) > 0.35f || air_ticks_ > 4);

  if (on_rope() || on_trunk_ || wall_sliding_) {
    if (anim_ != PlayerAnim::Climb) { anim_ = PlayerAnim::Climb; anim_ticks_ = 0; }
    if (wall_sliding_ || std::fabs(in.climb) > 0.05f || std::fabs(in.move_x) > 0.05f) ++anim_ticks_;
    anim_frame_ = (anim_ticks_ / 6) & 3;
  } else if (player_in_water()) {
    if (anim_ != PlayerAnim::Swim) { anim_ = PlayerAnim::Swim; anim_ticks_ = 0; }
    ++anim_ticks_;
    anim_frame_ = (anim_ticks_ / 8) & 3;
  } else if (double_jump_flash_ > 0) {
    anim_ = PlayerAnim::DoubleJump;
    const int elapsed = std::clamp(kDoubleJumpFlashFrames - double_jump_flash_, 0, kDoubleJumpFlashFrames - 1);
    anim_frame_ = std::clamp((elapsed * 4) / kDoubleJumpFlashFrames, 0, 3);
  } else if (in_air_anim) {
    if (anim_ != PlayerAnim::Jump) { anim_ = PlayerAnim::Jump; anim_ticks_ = 0; }
    ++anim_ticks_;
    anim_frame_ = (vy_rel < -0.15f) ? ((anim_ticks_ / 8) & 1) : (2 + ((anim_ticks_ / 8) & 1));
  } else if (std::fabs(in.move_x) > 0.05f || std::fabs(player().velocity().x) > 0.25f) {
    if (anim_ != PlayerAnim::Walk) { anim_ = PlayerAnim::Walk; anim_ticks_ = 0; }
    ++anim_ticks_;
    anim_frame_ = (anim_ticks_ / 6) & 3;
  } else {
    if (anim_ != PlayerAnim::Idle) { anim_ = PlayerAnim::Idle; anim_ticks_ = 0; }
    ++anim_ticks_;
    anim_frame_ = (anim_ticks_ / 16) & 3;
  }
}

int Sim::collected() const {
  int n = 0;
  for (const auto& e : scene_.entities()) n += (e.type == "collectible" && e.active) ? 1 : 0;
  return n;
}

int Sim::collectible_total() const {
  int n = 0;
  for (const auto& e : scene_.entities()) n += e.type == "collectible" ? 1 : 0;
  return n;
}

void Sim::check_collectibles() {
  const auto& p = player();
  const auto& ents = scene_.entities();
  const float r2 = kCollectReach * kCollectReach;
  for (std::size_t i = 0; i < ents.size(); ++i) {
    if (ents[i].type != "collectible" || ents[i].active) continue;
    const float dx = ents[i].x - p.pos.x, dy = ents[i].y - p.pos.y;
    if (dx * dx + dy * dy > r2) continue;
    const int old_max = max_hp();
    const bool was_up = dash_upgraded();
    scene_.set_active(i, true);  // agarrado: persiste hasta reset()
    pickup_flash_ = kPickupFlashFrames;
    sfx_ |= ew::audio::kSfxPickup;
    if (max_hp() > old_max) {
      hp_ = std::min(max_hp(), hp_ + 1);
      sfx_ |= ew::audio::kSfxAbility;
    }
    if (!was_up && dash_upgraded()) {
      dash_charges_ = max_dash_charges();
      sfx_ |= ew::audio::kSfxAbility;
    }
    trigger_entity_dialog(i, ew::map::DialogTrigger::Pickup);
  }
}

void Sim::check_abilities() {
  const auto& p = player();
  const auto& ents = scene_.entities();
  const float r2 = kAbilityReach * kAbilityReach;
  for (std::size_t i = 0; i < ents.size(); ++i) {
    if (ents[i].active) continue;
    uint32_t grant = 0;
    if (ents[i].type == "ability_double_jump") grant = kAbilityDoubleJump;
    else if (ents[i].type == "ability_dash") grant = kAbilityDash;
    else if (ents[i].type == "ability_wall_climb") grant = kAbilityWallClimb;
    else if (ents[i].type == "ability_reveal") grant = kAbilityReveal;
    else if (ents[i].type == "ability_sky_weapon") grant = kAbilitySkyWeapon;
    else continue;
    const float dx = ents[i].x - p.pos.x, dy = ents[i].y - p.pos.y;
    if (dx * dx + dy * dy > r2) continue;
    scene_.set_active(i, true);  // desbloqueada: persiste hasta reset()
    grant_ability(grant);
    ability_flash_ = kAbilityFlashFrames;
    sfx_ |= 128u;  // kSfxAbility
    trigger_entity_dialog(i, ew::map::DialogTrigger::Pickup);
  }
}

void Sim::reveal_blocks() {
  if (!has_ability(kAbilityReveal)) return;
  const auto& p = player().pos;
  const float reach = hero_reveal_reach();
  const float r2 = reach * reach;
  auto& ents = scene_.entities_mut();
  for (auto& e : ents) {
    if (e.type != "reveal_block" || e.active) continue;
    const float cx = e.x + float(kRevealWTiles * ew::map::kTileSize) * 0.5f;
    const float cy = e.y + float(kRevealHTiles * ew::map::kTileSize) * 0.5f;
    const float dx = cx - p.x, dy = cy - p.y;
    if (dx * dx + dy * dy <= r2) e.active = true;  // revelado de forma permanente
  }
}

// Palancas temporizadas: cuenta atrás determinista por entidad; al llegar a 0 cierra sus puertas.
void Sim::advance_timed_switches() {
  const auto& ents = scene_.entities();
  if (timed_left_.size() != ents.size()) timed_left_.resize(ents.size(), 0.f);
  for (std::size_t i = 0; i < ents.size(); ++i) {
    if (!is_timed_switch(ents[i].type) || timed_left_[i] <= 0.f) continue;
    timed_left_[i] -= kDt;
    if (timed_left_[i] <= 0.f) {
      timed_left_[i] = 0.f;
      scene_.set_linked(i, false);  // active = false + puertas enlazadas cerradas
      sfx_ |= ew::audio::kSfxSwitch;
    }
  }
}

// Al morir / R corto las palancas temporizadas vuelven a su estado cerrado (no se guardan "abiertas").
void Sim::reset_timed_switches() {
  const auto& ents = scene_.entities();
  if (timed_left_.size() != ents.size()) timed_left_.assign(ents.size(), 0.f);
  for (std::size_t i = 0; i < ents.size(); ++i) {
    if (!is_timed_switch(ents[i].type)) continue;
    timed_left_[i] = 0.f;
    if (ents[i].active) scene_.set_linked(i, false);
  }
}

// Cristales: caerles encima (pisotón) los rompe antes de que la física resuelva el empuje lateral.
// Se llama antes de world_.step; da un rebote corto y deja que el player atraviese el hueco.
void Sim::break_crystals_on_fall(Vec2 pre_pos, float pre_vy) {
  const float d = down();
  if (pre_vy * d < 0.8f) return;  // no venía cayendo contra su "abajo"
  const auto& ents = scene_.entities();
  const float ts = float(ew::map::kTileSize);
  for (std::size_t i = 0; i < ents.size(); ++i) {
    if (ents[i].type != "crystal" || ents[i].active) continue;
    const float l = ents[i].x, r = l + float(kCrystalWTiles) * ts;
    const float top = ents[i].y, bot = top + float(kCrystalHTiles) * ts;
    if (pre_pos.x + kPlayerRadius <= l + 0.5f || pre_pos.x - kPlayerRadius >= r - 0.5f) continue;
    // Borde delantero del círculo en el sentido de la caída y superficie del cristal.
    const float lead = d > 0 ? pre_pos.y + kPlayerRadius : pre_pos.y - kPlayerRadius;
    const float surface = d > 0 ? top : bot;
    const float gap = d > 0 ? (surface - lead) : (lead - surface);
    const float travel = pre_vy * d;  // px que recorrería este paso
    if (gap < -2.f || gap > std::max(travel + 2.f, 3.f)) continue;
    scene_.set_active(i, true);
    crystal_break_flash_ = kCrystalBreakFlashFrames;
    crystal_break_x_ = l + (r - l) * 0.5f;
    crystal_break_y_ = top + (bot - top) * 0.5f;
    for (int k = 0; k < 6; ++k) {
      const float sx = (k % 2 == 0) ? -1.f : 1.f;
      const float sy = (k < 2) ? -1.f : 1.f;
      spawn_dust(crystal_break_x_ + sx * 2.f, crystal_break_y_ + sy * 5.f, sx * (18.f + 4.f * float(k)),
                 -d * (10.f + 6.f * float(k % 3)), 0.30f, 1.6f, 0.42f, 0.92f, 1.0f);
    }
    sfx_ |= 512u;  // kSfxBreak
    trigger_impact(kHitstopEnemyFrames, kShakeBreakAmp, 9);
    auto& pl = world_.points()[player_];
    pl.set_velocity({pl.velocity().x, -d * kJumpSpeed * 0.45f * kDt});
    pl.grounded = false;
    return;
  }
}

void Sim::trigger_entity_dialog(std::size_t entity_idx, ew::map::DialogTrigger trig) {
  auto& dlgs = scene_.dialogs_mut();
  for (std::size_t k = 0; k < dlgs.size(); ++k) {
    auto& d = dlgs[k];
    if (d.entity != entity_idx || d.trigger != trig) continue;
    if (d.once && d.triggered) continue;
    d.triggered = true;
    pending_dialog_ = int(k);
    return;
  }
}

int Sim::nearby_interact_dialog() const {
  const auto& p = player().pos;
  const auto& ents = scene_.entities();
  const auto& dlgs = scene_.dialogs();
  int best = -1;
  float best_d2 = kDialogReach * kDialogReach;
  for (std::size_t k = 0; k < dlgs.size(); ++k) {
    const auto& d = dlgs[k];
    if (d.trigger != ew::map::DialogTrigger::Interact) continue;
    if (d.once && d.triggered) continue;
    if (d.entity >= ents.size()) continue;
    const auto& e = ents[d.entity];
    const float dx = e.x - p.x, dy = e.y - p.y, d2 = dx * dx + dy * dy;
    if (d2 <= best_d2) { best_d2 = d2; best = int(k); }
  }
  return best;
}

void Sim::check_dialogs_proximity() {
  const auto& p = player().pos;
  const auto& ents = scene_.entities();
  auto& dlgs = scene_.dialogs_mut();
  const float r2 = kDialogReach * kDialogReach;
  for (std::size_t k = 0; k < dlgs.size(); ++k) {
    auto& d = dlgs[k];
    if (d.trigger != ew::map::DialogTrigger::Proximity || d.triggered) continue;
    if (d.entity >= ents.size()) continue;
    const auto& e = ents[d.entity];
    const float dx = e.x - p.x, dy = e.y - p.y;
    if (dx * dx + dy * dy <= r2) {
      d.triggered = true;
      pending_dialog_ = int(k);
      return;
    }
  }
}

void Sim::check_goal() {
  if (finished_ || !bosses_defeated()) return;  // con un boss vivo la meta está cerrada
  const auto& p = player();
  auto finish = [&]() {
    finished_ = true;
    sfx_ |= 8u;
    const auto mname = scene_.map().string_at(1);
    if (mname == "world" || mname == "level3") pending_epilogue_ = true;
  };
  for (const auto& e : scene_.entities()) {
    if (e.type != "goal") continue;
    const float dx = e.x - p.pos.x, dy = e.y - p.pos.y;
    if (dx * dx + dy * dy <= kGoalReach * kGoalReach) { finish(); return; }
  }
  const int tx = int(std::floor(p.pos.x / float(ew::map::kTileSize)));
  const int ty = int(std::floor(p.pos.y / float(ew::map::kTileSize)));
  if (scene_.tile(tx, ty, ew::map::Layer::META) == kMetaGoal) finish();
}

bool Sim::take_epilogue_dialog(BossVictoryDialog& out) {
  if (!pending_epilogue_) return false;
  pending_epilogue_ = false;
  out.speaker = std::string(kEpilogueSpeaker);
  out.text = std::string(all_eggs_collected() ? kEpilogueTrueText : kEpilogueStandardText);
  return true;
}

void Sim::check_checkpoints() {
  const auto& p = player();
  const auto& ents = scene_.entities();
  const float r2 = kCheckpointReach * kCheckpointReach;
  for (std::size_t i = 0; i < ents.size(); ++i) {
    if (ents[i].type != "checkpoint") continue;
    const float dx = ents[i].x - p.pos.x, dy = ents[i].y - p.pos.y;
    if (dx * dx + dy * dy > r2) continue;
    if (ckpt_ == int(i)) {
      if (hp_ < max_hp()) hp_ = max_hp();
      return;  // la gravedad se guarda solo al activarlo
    }
    if (ckpt_ >= 0) scene_.set_active(std::size_t(ckpt_), false);
    ckpt_ = int(i);
    ckpt_flip_ = flip_;
    hp_ = max_hp();
    scene_.set_active(i, true);
    sfx_ |= 4u;  // kSfxCheckpoint
    return;
  }
}

void Sim::check_hazards() {
  if (invuln_ > 0 || finished_) return;
  const auto& p = player();
  const float ts = float(ew::map::kTileSize), r = p.radius;
  const int x0 = int(std::floor((p.pos.x - r) / ts)), x1 = int(std::floor((p.pos.x + r) / ts));
  const int y0 = int(std::floor((p.pos.y - r) / ts)), y1 = int(std::floor((p.pos.y + r) / ts));
  for (int ty = y0; ty <= y1; ++ty)
    for (int tx = x0; tx <= x1; ++tx) {
      if (scene_.tile(tx, ty, ew::map::Layer::META) != kMetaHazard) continue;
      const Vec2 c{std::clamp(p.pos.x, tx * ts, (tx + 1) * ts),
                   std::clamp(p.pos.y, ty * ts, (ty + 1) * ts)};
      if (ew::physics::length(p.pos - c) < r) { take_hit(c.x, c.y); return; }
    }
  if (p.pos.y > float(scene_.height_px()) + r || p.pos.y < -r) kill();  // caída fuera del mapa
}

void Sim::apply_flood() {
  bool on = false;
  for (const auto& e : scene_.entities())
    if (e.type == "flood_switch" && e.active) { on = true; break; }
  for (auto& w : water_) {
    if (w.x() < 400.f || w.x() >= 1280.f || w.initial_rest_y() >= 184.f) continue;  // solo la cisterna del Pozo se inunda
    const float tgt = on ? kFloodRestY : w.initial_rest_y();
    const float y = w.rest_y();
    const float dy = tgt - y;
    if (std::fabs(dy) < 0.05f) { w.set_rest_y(tgt); continue; }
    const float step = kFloodSpeed * kDt;
    w.set_rest_y(y + std::copysign(std::min(step, std::fabs(dy)), dy));
  }
}

bool Sim::call_elevator(float px, float py) {
  const auto& ents = scene_.entities();
  for (auto& m : movers_) {
    if (!m.is_elevator || m.wp.size() < 2) continue;
    if (m.ent >= ents.size() || !ents[m.ent].active) continue;
    if (std::fabs(px - (m.x + m.w * 0.5f)) > 28.f) continue;
    const float d0 = std::fabs(py - m.wp[0].y);
    const float d1 = std::fabs(py - m.wp[1].y);
    if (std::min(d0, d1) > 32.f) continue;
    const int closest = (d0 <= d1) ? 0 : 1;
    if (m.elev_target == closest && m.x == m.wp[std::size_t(closest)].x &&
        m.y == m.wp[std::size_t(closest)].y)
      continue;
    m.elev_target = closest;
    m.elev_wait = 0.f;
    return true;
  }
  return false;
}

void Sim::advance_movers() {
  using ew::physics::length;
  for (std::size_t i = 0; i < movers_.size(); ++i) {
    auto& m = movers_[i];
    m.prev_x = m.x;
    m.prev_y = m.y;
    if (m.wp.size() < 2 || !(m.speed > 0.f)) continue;
    if (m.is_elevator) {
      if (m.ent >= scene_.entities().size() || !scene_.entities()[m.ent].active) {
        m.x = m.wp[0].x;
        m.y = m.wp[0].y;
        m.elev_at = m.elev_target = 0;
        m.elev_wait = 0.f;
        continue;
      }
      const auto& tgt = m.wp[std::size_t(m.elev_target)];
      if (m.x == tgt.x && m.y == tgt.y) {
        m.elev_at = m.elev_target;
        if (m.elev_wait > 0.f) {
          m.elev_wait = std::max(0.f, m.elev_wait - kDt);
        } else if (ridden_ == int(i)) {
          m.elev_target = 1 - m.elev_at;
        }
      }
      const auto& dst = m.wp[std::size_t(m.elev_target)];
      if (m.x != dst.x || m.y != dst.y) {
        const float dx = dst.x - m.x, dy = dst.y - m.y;
        const float dist = std::hypot(dx, dy);
        const float step = m.speed * kDt;
        if (dist <= step) {
          m.x = dst.x;
          m.y = dst.y;
          m.elev_at = m.elev_target;
          m.elev_wait = std::max(m.pause, 0.65f);
        } else {
          m.x += (dx / dist) * step;
          m.y += (dy / dist) * step;
        }
      }
      continue;
    }
    const int n = int(m.wp.size());
    float leftover = kDt;
    int guard = 0;
    while (leftover > 1e-8f && guard++ < 16) {
      if (m.wait > 0.f) {
        const float d = std::min(m.wait, leftover);
        m.wait -= d;
        leftover -= d;
        continue;
      }
      int b = m.seg + m.dir;
      if (b < 0 || b >= n) { m.dir = -m.dir; b = m.seg + m.dir; }
      if (b < 0 || b >= n) break;
      const auto& A = m.wp[std::size_t(m.seg)];
      const auto& B = m.wp[std::size_t(b)];
      const float seg_len = length(B - A);
      if (seg_len < 1e-6f) {
        m.seg = b;
        m.dist = 0;
        if (m.seg + m.dir < 0 || m.seg + m.dir >= n) m.dir = -m.dir;
        m.wait = m.pause;
        continue;
      }
      const float remain = seg_len - m.dist;
      const float step = m.speed * leftover;
      if (step < remain) {
        m.dist += step;
        leftover = 0;
      } else {
        leftover = (step - remain) / m.speed;
        m.seg = b;
        m.dist = 0;
        if (m.seg + m.dir < 0 || m.seg + m.dir >= n) m.dir = -m.dir;
        m.wait = m.pause;
      }
    }
    int b = m.seg + m.dir;
    if (b < 0 || b >= n) b = m.seg;
    const auto& A = m.wp[std::size_t(m.seg)];
    const auto& B = m.wp[std::size_t(b)];
    const float seg_len = length(B - A);
    const float t = seg_len > 1e-6f ? m.dist / seg_len : 0.f;
    m.x = A.x + (B.x - A.x) * t;
    m.y = A.y + (B.y - A.y) * t;
  }
}

void Sim::carry_player() {
  if (held_ || ridden_ < 0 || ridden_ >= int(movers_.size())) return;
  const auto& m = movers_[std::size_t(ridden_)];
  const float dx = m.x - m.prev_x, dy = m.y - m.prev_y;
  if (dx == 0.f && dy == 0.f) return;
  auto& p = world_.points()[player_];
  p.pos.x += dx; p.pos.y += dy;
  p.prev.x += dx; p.prev.y += dy;
}

namespace {
// Círculo vs AABB. Empuja afuera, fricción como en tiles, grounded si sale por arriba (n.y < -0.5).
bool collide_circle_aabb(ew::physics::Point& p, float l, float top, float r, float bot) {
  const float gs = p.gscale < 0 ? -1.f : 1.f;
  using ew::physics::Vec2;
  using ew::physics::dot;
  using ew::physics::length;
  const Vec2 closest{std::clamp(p.pos.x, l, r), std::clamp(p.pos.y, top, bot)};
  const Vec2 d = p.pos - closest;
  const float dist = length(d);
  Vec2 n;
  float pen;
  if (dist > 1e-6f) {
    if (dist >= p.radius) return false;
    n = d * (1.f / dist);
    pen = p.radius - dist;
  } else {
    const float left = p.pos.x - l, right = r - p.pos.x;
    const float up = p.pos.y - top, down = bot - p.pos.y;
    const float m = std::min({left, right, up, down});
    n = m == left ? Vec2{-1, 0} : m == right ? Vec2{1, 0} : m == up ? Vec2{0, -1} : Vec2{0, 1};
    pen = m + p.radius;
  }
  p.pos += n * pen;
  Vec2 v = p.pos - p.prev;
  const float vn = dot(v, n);
  if (vn < 0) v -= n * vn;
  const Vec2 vt = v - n * dot(v, n);
  v -= vt * 0.08f;
  p.prev = p.pos - v;
  if (n.y * gs < -0.5f) p.grounded = true;  // apoyado contra su gravedad (arriba si está invertida)
  return true;
}

bool circle_hits_aabb(ew::physics::Vec2 c, float rad, float l, float top, float r, float bot, float eps) {
  using ew::physics::Vec2;
  using ew::physics::length;
  const Vec2 closest{std::clamp(c.x, l, r), std::clamp(c.y, top, bot)};
  return length(c - closest) < rad - eps;
}
}  // namespace

void Sim::collide_movers() {
  if (movers_.empty()) { ridden_ = -1; return; }
  auto& pts = world_.points();
  const uint32_t skip = held_ ? player_ : ~0u;  // colgado: el nodo representa al player
  int ride = -1;
  for (int it = 0; it < 4; ++it) {
    for (int i = 0; i < int(movers_.size()); ++i) {
      const auto& m = movers_[std::size_t(i)];
      const float l = m.x, top = m.y, r = m.x + m.w, bot = m.y + m.h;
      for (uint32_t k = 0; k < uint32_t(pts.size()); ++k) {
        auto& p = pts[k];
        if (p.inv_mass == 0 || !p.collide_tiles || k == skip) continue;
        const bool was_grounded = p.grounded;
        if (collide_circle_aabb(p, l, top, r, bot) && k == player_ && p.grounded && !was_grounded)
          ride = i;
        else if (k == player_ && p.grounded && ride < 0 &&
                 (flip_ ? p.pos.y - p.radius >= bot - 1.f : p.pos.y + p.radius <= top + 1.f) &&
                 p.pos.x + p.radius > l && p.pos.x - p.radius < r)
          ride = i;
      }
    }
  }
  if (!held_) ridden_ = ride;
  else ridden_ = -1;

  // Aplastamiento: si después de empujar el player sigue metido en un sólido (tile u
  // otra plataforma) más que un epsilon, muere. Quien queda solo apoyado no pisa esto.
  if (held_ || invuln_ > 0 || finished_) return;
  auto& pl = pts[player_];
  constexpr float eps = 0.15f;
  const float ts = float(ew::map::kTileSize), rad = pl.radius;
  const int x0 = int(std::floor((pl.pos.x - rad) / ts)), x1 = int(std::floor((pl.pos.x + rad) / ts));
  const int y0 = int(std::floor((pl.pos.y - rad) / ts)), y1 = int(std::floor((pl.pos.y + rad) / ts));
  for (int ty = y0; ty <= y1; ++ty)
    for (int tx = x0; tx <= x1; ++tx) {
      if (!scene_.solid_tile(tx, ty)) continue;
      const ew::physics::Vec2 c{std::clamp(pl.pos.x, tx * ts, (tx + 1) * ts),
                                std::clamp(pl.pos.y, ty * ts, (ty + 1) * ts)};
      if (ew::physics::length(pl.pos - c) < rad - eps) { kill(); return; }
    }
  for (const auto& m : movers_) {
    if (circle_hits_aabb(pl.pos, rad, m.x, m.y, m.x + m.w, m.y + m.h, eps)) { kill(); return; }
  }
}

void Sim::break_walls_on_dash() {
  const auto& pl = player();
  const float reach_x = pl.pos.x + float(dash_dir_) * 4.5f;
  const auto& ents = scene_.entities();
  for (std::size_t i = 0; i < ents.size(); ++i) {
    const bool wall = ents[i].type == "break_wall";
    const bool crystal = ents[i].type == "crystal";
    if ((!wall && !crystal) || ents[i].active) continue;
    const float w = crystal ? float(kCrystalWTiles * ew::map::kTileSize) : float(kDoorWTiles * ew::map::kTileSize);
    const float h = crystal ? float(kCrystalHTiles * ew::map::kTileSize) : float(kDoorHTiles * ew::map::kTileSize);
    if (circle_hits_aabb({reach_x, pl.pos.y}, kPlayerRadius + 1.5f,
                         ents[i].x, ents[i].y, ents[i].x + w, ents[i].y + h, 0.f)) {
      scene_.set_active(i, true);
      if (crystal) {
        crystal_break_flash_ = kCrystalBreakFlashFrames;
        crystal_break_x_ = ents[i].x + w * 0.5f;
        crystal_break_y_ = ents[i].y + h * 0.5f;
        for (int k = 0; k < 6; ++k) {
          const float sx = (k % 2 == 0) ? -1.f : 1.f;
          const float sy = (k < 2) ? -1.f : 1.f;
          spawn_dust(crystal_break_x_ + sx * 2.f, crystal_break_y_ + sy * 5.f, sx * (20.f + 4.f * float(k)),
                     float(k % 3) * 6.f - 6.f, 0.28f, 1.5f, 0.48f, 0.94f, 1.0f);
        }
      } else {
        wall_break_flash_ = kWallBreakFlashFrames;
        wall_break_x_ = ents[i].x + w * 0.5f;
        wall_break_y_ = ents[i].y + h * 0.5f;
      }
      sfx_ |= 512u;  // kSfxBreak
      trigger_impact(kHitstopEnemyFrames, kShakeBreakAmp, 9);
    }
  }
}

}  // namespace ew::game

namespace ew::game {

void Sim::collide_bosses() {
  if ((bosses_.empty() && fireballs_.empty()) || finished_) return;
  auto& pts = world_.points();
  auto& pl = pts[player_];
  const float r = pl.radius, d = down();
  for (auto& b : bosses_) {
    if (b.defeated) continue;
    const float bw = b.width(), bh = b.height();
    const float l = b.x - bw * 0.5f, rt = b.x + bw * 0.5f, top = b.y - bh, bot = b.y;
    const ew::physics::Vec2 c{std::clamp(pl.pos.x, l, rt), std::clamp(pl.pos.y, top, bot)};
    if (ew::physics::length(pl.pos - c) >= r) continue;
    if (b.hurt > 0) continue;  // recién golpeado: se lo puede atravesar
    // Pisotón: el player va hacia su "abajo" y su centro está del lado de su "arriba" del boss.
    const float vy = pl.velocity().y;
    const float stomp_tol = b.pepe ? 8.f : 4.f;
    const bool from_above = d > 0 ? (vy > 0.f && pl.pos.y <= top + stomp_tol)
                                  : (vy < 0.f && pl.pos.y >= bot - stomp_tol);
    if (from_above) {
      ++b.hits;
      b.hurt = kBossHurtSec;
      sfx_ |= 16u | 1024u;  // kSfxSwitch | kSfxHit (golpe)
      // Rebote: fuera de la caja y con impulso contra su gravedad.
      if (held_) release();
      if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
      if (has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
      pl.pos.y = d > 0 ? top - r : bot + r;
      pl.set_velocity({pl.velocity().x, -d * kJumpSpeed * 0.9f * kDt});
      if (b.hits >= b.max_hits()) {
        b.defeated = true;
        fireballs_.clear();
        scene_.set_linked(b.ent, true);  // abre las puertas linkeadas
        if (b.subboss) grant_ability(kAbilityWeapon);  // vencer un sub-boss desbloquea el arma del héroe
        const float cy = b.y - bh * 0.5f;
        const BossKind kind = b.dragon ? BossKind::Wyrm : (b.sentinel ? BossKind::Sentinel : (b.pepe ? BossKind::Pepe : (b.guardian2 ? BossKind::Guardian2 : BossKind::Watcher)));
        victory_.start(b.x, cy, kind);
        boss_burst_x_ = b.x;
        boss_burst_y_ = cy;
        boss_burst_ = victory_.in_defeat_anim() ? std::max(1, int(std::ceil(victory_.anim_remaining() / kDt))) : 0;
        wind_.push_impulse(b.x, b.y, 3.6f, 44.f, 0.55f);
        sfx_ |= 4u | 2048u;  // kSfxCheckpoint | kSfxBossCrt (rayos catódicos)
        trigger_impact(kHitstopDefeatFrames, kShakeBossAmp, 14);
      } else {
        trigger_impact(kHitstopEnemyFrames, kShakeHitAmp, 10);
      }
      return;
    }
    if (invuln_ > 0) continue;
    take_hit(b.x, b.y - bh * 0.5f);
    return;
  }
  // Proyectiles enemigos (fuego, escupitajo verde ácido y bola gomosa): sacan 1 vida salvo invuln/Dash.
  if (invuln_ == 0 && dash_ticks_ == 0) {
    for (std::size_t fi = 0; fi < fireballs_.size(); ++fi) {
      const auto& fb = fireballs_[fi];
      const float pr = (fb.kind == uint8_t(ProjectileKind::GumBall))
                           ? kGumRadius
                           : ((fb.kind == uint8_t(ProjectileKind::Acid)) ? kAcidRadius : kFireballRadius);
      const float hit_r = r + pr;
      const float dx = fb.x - pl.pos.x, dy = fb.y - pl.pos.y;
      if (dx * dx + dy * dy < hit_r * hit_r) {
        const float fx = fb.x, fy = fb.y;
        fireballs_[fi] = fireballs_.back();
        fireballs_.pop_back();
        take_hit(fx, fy);
        return;
      }
    }
  }
}

void Sim::advance_imps() {
  const auto& pl_pos = world_.points()[player_].pos;
  for (auto& im : imps_) {
    if (im.defeated) continue;
    if (im.hurt > 0.f) im.hurt = std::max(0.f, im.hurt - kDt);
    im.phase += kDt * 5.2f;
    float spd = kImpSpeed;
    if (im.kind == uint8_t(ImpKind::PepeLing))
      spd = kImpSpeed * (0.45f + 0.85f * std::max(0.f, std::sin(im.phase)));
    else if (im.kind == uint8_t(ImpKind::AcidSpitter))
      spd = 24.f;
    else if (im.kind == uint8_t(ImpKind::GumThrower))
      spd = 30.f;
    im.x += float(im.dir) * spd * kDt;
    if (im.x > im.home_x + kImpRange) { im.x = im.home_x + kImpRange; im.dir = -1; }
    if (im.x < im.home_x - kImpRange) { im.x = im.home_x - kImpRange; im.dir = 1; }

    if (im.kind == uint8_t(ImpKind::AcidSpitter) || im.kind == uint8_t(ImpKind::GumThrower)) {
      if (im.shoot_cd > 0.f) im.shoot_cd = std::max(0.f, im.shoot_cd - kDt);
      const float dx = pl_pos.x - im.x;
      const float dy = pl_pos.y - (im.y - 6.f);
      const float max_dx = (im.kind == uint8_t(ImpKind::AcidSpitter)) ? 185.f : 195.f;
      if (im.shoot_cd <= 0.f && std::fabs(dx) <= max_dx && std::fabs(dy) <= 84.f && fireballs_.size() < 16) {
        const int aim = (dx >= 0.f) ? 1 : -1;
        im.dir = aim;
        if (im.kind == uint8_t(ImpKind::AcidSpitter)) {
          fireballs_.push_back({im.x + float(aim) * 6.f, im.y - 6.f, float(aim) * 96.f, -54.f, 1.7f,
                                uint8_t(ProjectileKind::Acid), 0});
          im.shoot_cd = 2.1f;
        } else {
          fireballs_.push_back({im.x + float(aim) * 6.f, im.y - 7.f, float(aim) * 108.f, -88.f, 3.2f,
                                uint8_t(ProjectileKind::GumBall), 3});
          im.shoot_cd = 2.5f;
        }
      }
    }
  }
}

void Sim::collide_imps() {
  if (imps_.empty() || finished_) return;
  auto& pts = world_.points();
  auto& pl = pts[player_];
  const float r = pl.radius, d = down();
  for (auto& im : imps_) {
    if (im.defeated) continue;
    const float l = im.x - kImpW * 0.5f, rt = im.x + kImpW * 0.5f, top = im.y - kImpH, bot = im.y;
    const ew::physics::Vec2 c{std::clamp(pl.pos.x, l, rt), std::clamp(pl.pos.y, top, bot)};
    if (ew::physics::length(pl.pos - c) >= r) continue;
    const float vy = pl.velocity().y;
    const bool from_above = d > 0 ? (vy > 0.f && pl.pos.y <= top + 4.f) : (vy < 0.f && pl.pos.y >= bot - 4.f);
    if (dash_ticks_ > 0 || from_above) {
      if (im.hurt <= 0.f) {
        const int dmg = (dash_ticks_ > 0) ? 2 : 1;
        im.hp = std::max(0, im.hp - dmg);
        im.hurt = kEnemyHurtSec;
        if (im.hp <= 0) im.defeated = true;
        wind_.push_impulse(im.x, im.y, float(im.dir) * 2.0f, 22.f, 0.35f);
        sfx_ |= 1024u;  // kSfxHit
        trigger_impact(3, 2.2f, 8);
      }
      if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
      if (has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
      if (dash_ticks_ == 0 && from_above) {
        pl.pos.y = d > 0 ? top - r : bot + r;
        pl.set_velocity({pl.velocity().x, -d * kJumpSpeed * 0.85f * kDt});
      }
      return;
    }
    if (invuln_ > 0 || im.hurt > 0.f) continue;
    take_hit(im.x, im.y - kImpH * 0.5f);
    return;
  }
}

void Sim::advance_bats() {
  const auto& pl_pos = world_.points()[player_].pos;
  for (auto& b : bats_) {
    if (b.defeated) continue;
    if (b.hurt > 0.f) b.hurt = std::max(0.f, b.hurt - kDt);
    b.t += kDt;
    if (b.pterosaur) {
      b.x += float(b.dir) * kPterosaurSpeed * kDt;
      if (b.x > b.home_x + kPterosaurRange) { b.x = b.home_x + kPterosaurRange; b.dir = -1; }
      if (b.x < b.home_x - kPterosaurRange) { b.x = b.home_x - kPterosaurRange; b.dir = 1; }
      const float dx = std::fabs(pl_pos.x - b.x);
      const float dy = pl_pos.y - b.home_y;
      const float target_dive = (dx < 76.f && dy > 0.f && dy < 72.f) ? std::min(28.f, dy * 0.65f) : 0.f;
      b.dive += (target_dive - b.dive) * 3.5f * kDt;
      b.y = b.home_y + b.dive + std::sin(b.t * 3.4f) * 8.f;
    } else {
      b.x += float(b.dir) * kBatSpeed * kDt;
      b.y = b.home_y + std::sin(b.t * 5.2f) * 6.5f;
      if (b.x > b.home_x + kBatRange) { b.x = b.home_x + kBatRange; b.dir = -1; }
      if (b.x < b.home_x - kBatRange) { b.x = b.home_x - kBatRange; b.dir = 1; }
    }
  }
}

void Sim::collide_bats() {
  if (bats_.empty() || finished_) return;
  auto& pts = world_.points();
  auto& pl = pts[player_];
  const float r = pl.radius, d = down();
  for (auto& b : bats_) {
    if (b.defeated) continue;
    const float bw = b.pterosaur ? kPterosaurW : kBatW;
    const float bh = b.pterosaur ? kPterosaurH : kBatH;
    const float l = b.x - bw * 0.5f, rt = b.x + bw * 0.5f;
    const float top = b.y - bh * 0.5f, bot = b.y + bh * 0.5f;
    const ew::physics::Vec2 c{std::clamp(pl.pos.x, l, rt), std::clamp(pl.pos.y, top, bot)};
    if (ew::physics::length(pl.pos - c) >= r) continue;
    const float vy = pl.velocity().y;
    const bool from_above = d > 0 ? (vy > 0.f && pl.pos.y <= top + 2.f) : (vy < 0.f && pl.pos.y >= bot - 2.f);
    if (dash_ticks_ > 0 || from_above) {
      if (b.hurt <= 0.f) {
        const int dmg = (dash_ticks_ > 0) ? 2 : 1;
        b.hp = std::max(0, b.hp - dmg);
        b.hurt = kEnemyHurtSec;
        if (b.hp <= 0) b.defeated = true;
        wind_.push_impulse(b.x, b.y, float(b.dir) * 2.0f, 22.f, 0.35f);
        sfx_ |= 1024u;  // kSfxHit
        trigger_impact(3, 2.2f, 8);
      }
      if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
      if (has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
      if (dash_ticks_ == 0 && from_above) {
        pl.pos.y = d > 0 ? (top - r) : (bot + r);
        pl.set_velocity({pl.velocity().x, -d * kJumpSpeed * 0.85f * kDt});
      }
      return;
    }
    if (invuln_ > 0 || b.hurt > 0.f) continue;
    take_hit(b.x, b.y);
    return;
  }
}

void Sim::advance_crustaceans() {
  for (auto& cr : crustaceans_) {
    if (cr.defeated) continue;
    if (cr.hurt > 0.f) cr.hurt = std::max(0.f, cr.hurt - kDt);
    cr.x += float(cr.dir) * kCrustaceanSpeed * kDt;
    if (cr.x > cr.home_x + kCrustaceanRange) { cr.x = cr.home_x + kCrustaceanRange; cr.dir = -1; }
    if (cr.x < cr.home_x - kCrustaceanRange) { cr.x = cr.home_x - kCrustaceanRange; cr.dir = 1; }
  }
}

void Sim::collide_crustaceans(float pre_vy) {
  if (crustaceans_.empty() || finished_) return;
  auto& pts = world_.points();
  auto& pl = pts[player_];
  const float r = pl.radius, d = down();
  for (auto& cr : crustaceans_) {
    if (cr.defeated) continue;
    const float l = cr.x - kCrustaceanW * 0.5f, rt = cr.x + kCrustaceanW * 0.5f;
    const float top = cr.y - kCrustaceanH, bot = cr.y;
    const ew::physics::Vec2 c{std::clamp(pl.pos.x, l, rt), std::clamp(pl.pos.y, top, bot)};
    if (ew::physics::length(pl.pos - c) >= r) continue;
    const float vy = pl.velocity().y;
    const bool from_above = d > 0 ? (vy > 0.f && pl.pos.y <= top + 4.f) : (vy < 0.f && pl.pos.y >= bot - 4.f);
    if (dash_ticks_ > 0) {
      if (cr.hurt <= 0.f) {
        cr.hp = std::max(0, cr.hp - 2);
        cr.hurt = kEnemyHurtSec;
        if (cr.hp <= 0) cr.defeated = true;
        wind_.push_impulse(cr.x, cr.y, float(cr.dir) * 2.2f, 24.f, 0.35f);
        sfx_ |= 512u | 1024u;  // kSfxBreak | kSfxHit
        trigger_impact(kHitstopEnemyFrames, kShakeBreakAmp, 9);
      }
      if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
      if (has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
      return;
    }
    if (from_above) {
      const float fall_speed = std::max(vy * d, pre_vy * d);
      if (fall_speed >= kCrustaceanHeavyStompVy) {
        // Pisotón de gran caída: daña seriamente el caparazón (2 de daño)
        if (cr.hurt <= 0.f) {
          cr.hp = std::max(0, cr.hp - 2);
          cr.hurt = kEnemyHurtSec;
          if (cr.hp <= 0) cr.defeated = true;
          wind_.push_impulse(cr.x, cr.y, float(cr.dir) * 2.2f, 24.f, 0.35f);
          sfx_ |= 512u | 1024u;  // kSfxBreak | kSfxHit
          trigger_impact(kHitstopEnemyFrames, kShakeBreakAmp, 9);
        }
        if (has_ability(kAbilityDoubleJump)) air_jumps_ = 1;
        if (has_ability(kAbilityDash)) dash_charges_ = max_dash_charges();
        pl.pos.y = d > 0 ? top - r : bot + r;
        pl.set_velocity({pl.velocity().x, -d * kJumpSpeed * 0.85f * kDt});
      } else {
        // Salto ligero: el caparazón rígido amortigua y hace rebotar al jugador sin sufrir daño
        sfx_ |= 1024u;  // kSfxHit
        trigger_impact(2, 1.5f, 6);
        pl.pos.y = d > 0 ? top - r : bot + r;
        pl.set_velocity({pl.velocity().x, -d * kJumpSpeed * 0.75f * kDt});
      }
      return;
    }
    if (invuln_ > 0 || cr.hurt > 0.f) continue;
    take_hit(cr.x, cr.y - kCrustaceanH * 0.5f);
    return;
  }
}

void Sim::advance_weapons() {
  auto hit_boss = [&](Boss& b, int dmg) {
    b.hits = std::min(b.max_hits(), b.hits + dmg);
    b.hurt = kBossHurtSec;
    sfx_ |= 16u | 1024u;
    trigger_impact(kHitstopEnemyFrames, kShakeBossAmp, 10);
    if (b.hits >= b.max_hits()) {
      b.defeated = true;
      fireballs_.clear();
      scene_.set_linked(b.ent, true);
      if (b.subboss) grant_ability(kAbilityWeapon);  // vencer un sub-boss desbloquea el arma del héroe
      const float cy = b.y - b.height() * 0.5f;
      const BossKind kind = b.dragon ? BossKind::Wyrm : (b.sentinel ? BossKind::Sentinel : (b.pepe ? BossKind::Pepe : (b.guardian2 ? BossKind::Guardian2 : BossKind::Watcher)));
      victory_.start(b.x, cy, kind);
    }
  };
  auto box_hit = [](float ax0, float ax1, float ay0, float ay1, float bx0, float bx1, float by0, float by1) {
    return ax0 <= bx1 && ax1 >= bx0 && ay0 <= by1 && ay1 >= by0;
  };

  if (attack_timer_ > 0.f) {
    const auto& pl = world_.points()[player_];
    const bool is_axe = (weapon_kind() == WeaponKind::Axe);
    const float reach = is_axe ? 26.f : 22.f;
    const int dmg = is_axe ? 2 : 1;
    const float x0 = attack_dir_ > 0 ? pl.pos.x : pl.pos.x - reach;
    const float x1 = attack_dir_ > 0 ? pl.pos.x + reach : pl.pos.x;
    const float y0 = pl.pos.y - 12.f;
    const float y1 = pl.pos.y + 8.f;
    for (auto& im : imps_) {
      if (im.defeated || im.hurt > 0.f) continue;
      if (box_hit(x0, x1, y0, y1, im.x - kImpW * 0.5f, im.x + kImpW * 0.5f, im.y - kImpH, im.y)) {
        im.hp = std::max(0, im.hp - dmg);
        im.hurt = kEnemyHurtSec;
        if (im.hp <= 0) im.defeated = true;
        sfx_ |= 1024u;
        trigger_impact(3, 2.2f, 8);
      }
    }
    for (auto& bt : bats_) {
      if (bt.defeated || bt.hurt > 0.f) continue;
      const float bw = bt.pterosaur ? kPterosaurW * 0.5f : 6.f;
      const float bh = bt.pterosaur ? kPterosaurH * 0.5f : 6.f;
      if (box_hit(x0, x1, y0, y1, bt.x - bw, bt.x + bw, bt.y - bh, bt.y + bh)) {
        bt.hp = std::max(0, bt.hp - dmg);
        bt.hurt = kEnemyHurtSec;
        if (bt.hp <= 0) bt.defeated = true;
        sfx_ |= 1024u;
        trigger_impact(3, 2.0f, 8);
      }
    }
    for (auto& cr : crustaceans_) {
      if (cr.defeated || cr.hurt > 0.f) continue;
      if (box_hit(x0, x1, y0, y1, cr.x - kCrustaceanW * 0.5f, cr.x + kCrustaceanW * 0.5f, cr.y - kCrustaceanH, cr.y)) {
        cr.hp = std::max(0, cr.hp - dmg);
        cr.hurt = kEnemyHurtSec;
        if (cr.hp <= 0) cr.defeated = true;
        sfx_ |= 512u | 1024u;
        trigger_impact(kHitstopEnemyFrames, kShakeBreakAmp, 9);
      }
    }
    for (auto& b : bosses_) {
      if (b.defeated || b.hurt > 0.f) continue;
      const float bw = b.width(), bh = b.height();
      if (box_hit(x0, x1, y0, y1, b.x - bw * 0.5f, b.x + bw * 0.5f, b.y - bh, b.y)) {
        hit_boss(b, 1);  // 3 estocadas al sub-boss, 6 estocadas a los bosses principales
      }
    }
  }

  for (std::size_t i = 0; i < arrows_.size();) {
    auto& a = arrows_[i];
    a.x += a.vx * kDt;
    if (!a.solar) a.vy += 65.f * kDt;
    a.y += a.vy * kDt;
    a.life -= kDt;
    const int admg = a.solar ? 2 : 1;
    bool hit = (a.life <= 0.f || scene_.solid_px(a.x, a.y));
    if (!hit) {
      for (auto& im : imps_) {
        if (im.defeated || im.hurt > 0.f) continue;
        if (box_hit(a.x - 3.f, a.x + 3.f, a.y - 3.f, a.y + 3.f, im.x - kImpW * 0.5f, im.x + kImpW * 0.5f, im.y - kImpH, im.y)) {
          im.hp = std::max(0, im.hp - admg);
          im.hurt = kEnemyHurtSec;
          if (im.hp <= 0) im.defeated = true;
          sfx_ |= 1024u;
          hit = true;
          break;
        }
      }
    }
    if (!hit) {
      for (auto& bt : bats_) {
        if (bt.defeated || bt.hurt > 0.f) continue;
        const float bw = bt.pterosaur ? kPterosaurW * 0.5f : 6.f;
        const float bh = bt.pterosaur ? kPterosaurH * 0.5f : 6.f;
        if (box_hit(a.x - 3.f, a.x + 3.f, a.y - 3.f, a.y + 3.f, bt.x - bw, bt.x + bw, bt.y - bh, bt.y + bh)) {
          bt.hp = std::max(0, bt.hp - admg);
          bt.hurt = kEnemyHurtSec;
          if (bt.hp <= 0) bt.defeated = true;
          sfx_ |= 1024u;
          hit = true;
          break;
        }
      }
    }
    if (!hit) {
      for (auto& cr : crustaceans_) {
        if (cr.defeated || cr.hurt > 0.f) continue;
        if (box_hit(a.x - 3.f, a.x + 3.f, a.y - 3.f, a.y + 3.f, cr.x - kCrustaceanW * 0.5f, cr.x + kCrustaceanW * 0.5f, cr.y - kCrustaceanH, cr.y)) {
          cr.hp = std::max(0, cr.hp - admg);
          cr.hurt = kEnemyHurtSec;
          if (cr.hp <= 0) cr.defeated = true;
          sfx_ |= 512u | 1024u;
          hit = true;
          break;
        }
      }
    }
    if (!hit) {
      for (auto& b : bosses_) {
        if (b.defeated || b.hurt > 0.f) continue;
        const float bw = b.width(), bh = b.height();
        if (box_hit(a.x - 3.f, a.x + 3.f, a.y - 3.f, a.y + 3.f, b.x - bw * 0.5f, b.x + bw * 0.5f, b.y - bh, b.y)) {
          hit_boss(b, 1);
          hit = true;
          break;
        }
      }
    }
    if (hit) arrows_.erase(arrows_.begin() + std::ptrdiff_t(i));
    else ++i;
  }
}

}  // namespace ew::game
