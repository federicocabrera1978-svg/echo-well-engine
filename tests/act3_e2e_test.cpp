// Test E2E sin GL del Acto III: La Superficie (mundo abierto 20x5 = 100 zonas).
// Valida: 100 zonas con tema `superficie`, 5 árboles gigantes trepables (META 5 = kMetaClimb)
// con premios en copas (arma nueva Lanza Solar `ability_sky_weapon`, Aves Raras doradas y
// Pterosaurios), pocos Dragones de fondo cruzando de largo sin rebotar, monstruos nuevos
// (`acid_spitter` con escupitajo verde ácido y `gum_thrower` con bola gomosa rebotadora que
// sacan 1 vida), sub-boss Pepe (3 golpes) y jefe final Dragón (6 golpes) hasta la meta.
#include "game/campaign.hpp"
#include "game/frame_view.hpp"
#include "game/lighting.hpp"
#include "game/scene.hpp"
#include "game/sim.hpp"

#include <cmath>
#include <cstdio>
#include <string>

#define CHECK(c)                                                              \
  do {                                                                        \
    if (!(c)) {                                                               \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);       \
      return 1;                                                               \
    }                                                                         \
  } while (0)

using namespace ew;
using game::FrameData;
using game::Scene;
using game::Sim;

static void place(Sim& s, float x, float y, float vy = 0.f) {
  auto& p = s.world().points()[s.player_index()];
  p.pos = {x, y};
  p.prev = {x, y - vy};
  p.force = {};
  p.grounded = false;
  s.scene().follow(x, y);
}

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "uso: act3_e2e_test <act3.ewmap>\n");
    return 2;
  }
  Scene scene;
  std::string err;
  CHECK(scene.load(argv[1], err));
  CHECK(scene.map().string_at(1) == "act3");
  CHECK(scene.map().header().map_w_chunks == 20 && scene.map().header().map_h_chunks == 5);
  CHECK(game::next_campaign_map("ep8") == "act3");
  CHECK(game::next_level_label("ep8", "act3") == "INICIAR ACTO III");
  CHECK(game::next_campaign_map("act3").empty());
  CHECK(game::is_act_finale("act3"));

  // Verificar los 100 chunks con tema superficie y luz diurna (oscuridad < 0.2).
  for (int cy = 0; cy < 5; ++cy) {
    for (int cx = 0; cx < 20; ++cx) {
      const auto bd = scene.backdrop(cx, cy);
      CHECK(bd.theme == uint16_t(map::BackdropTheme::Superficie));
    }
  }
  CHECK(game::biome_darkness(map::BackdropTheme::Superficie) < 0.20f);

  // Solo 5 árboles gigantes trepables (cx = 2, 6, 10, 14, 18), claros abiertos en el resto.
  int tree_chunks_found = 0;
  for (int cx = 0; cx < 20; ++cx) {
    bool has_trunk = false;
    for (int lx = 0; lx < 40; ++lx) {
      if (scene.tile(cx * 40 + lx, 60, map::Layer::META) == Sim::kMetaClimb) {
        has_trunk = true;
        break;
      }
    }
    if (has_trunk) ++tree_chunks_found;
  }
  CHECK(tree_chunks_found == 5);

  Sim sim(scene);
  int acid_spitters = 0, gum_throwers = 0, pterosaurs = 0, pepe_lings = 0;
  for (int i = 0; i < sim.imp_count(); ++i) {
    const auto k = sim.imp(i).kind;
    if (k == uint8_t(Sim::ImpKind::AcidSpitter)) ++acid_spitters;
    else if (k == uint8_t(Sim::ImpKind::GumThrower)) ++gum_throwers;
    else if (k == uint8_t(Sim::ImpKind::PepeLing)) ++pepe_lings;
  }
  for (int i = 0; i < sim.bat_count(); ++i)
    if (sim.bat(i).pterosaur) ++pterosaurs;
  CHECK(acid_spitters >= 6);
  CHECK(gum_throwers >= 6);
  CHECK(pterosaurs >= 4);
  CHECK(pepe_lings >= 8);
  CHECK(sim.collectible_total() == 5);

  // Fauna de fondo sobria: pocos Dragones (3), pocos Elefantes (3), Aves Raras (2), 0 panteras.
  int dragons_bg = 0, elephants = 0, rare_birds = 0, panthers = 0;
  for (const auto& e : scene.entities()) {
    if (e.type == "wildlife_dragon") ++dragons_bg;
    if (e.type == "wildlife_elephant") ++elephants;
    if (e.type == "wildlife_rare_bird") ++rare_birds;
    if (e.type == "wildlife_panther") ++panthers;
  }
  CHECK(panthers == 0);
  CHECK(dragons_bg >= 2 && dragons_bg <= 4);
  CHECK(elephants >= 2 && elephants <= 4);
  CHECK(rare_birds >= 2);

  // Verificar que los dragones de fondo cruzan de largo en una sola dirección sin oscilar.
  {
    float prev_x = 0.f;
    int prev_dir = 0;
    game::eval_wildlife_motion(1000.f, 0.f, 2u, 18.f, 1920.f, prev_x, prev_dir);
    CHECK(prev_dir == 1);
    for (int step = 1; step <= 20; ++step) {
      float x = 0.f;
      int d = 0;
      game::eval_wildlife_motion(1000.f, float(step) * 1.0f, 2u, 18.f, 1920.f, x, d);
      CHECK(d == prev_dir);
      CHECK(x > prev_x + 17.f);
      prev_x = x;
    }
  }

  // Trepar Árbol #1 (cx=2, trunk_x=100 -> x=808 px) desde el suelo hasta la copa y agarrar Lanza Solar.
  {
    CHECK(!sim.has_ability(game::kAbilitySkyWeapon));
    place(sim, 808.f, 880.f);
    CHECK(sim.can_climb_trunk());
    for (int f = 0; f < 660; ++f) {
      sim.step({.climb = -1.f});
      if (f == 10) CHECK(sim.on_trunk());
      if (sim.player().pos.y < 142.f) break;
    }
    CHECK(sim.player().pos.y < 156.f);
    // Saltar desde el tronco y agarrar el premio de la copa: Lanza Solar (`ability_sky_weapon`).
    sim.step({.jump = true});
    CHECK(!sim.on_trunk());
    const auto* sky = scene.find_type("ability_sky_weapon");
    CHECK(sky);
    place(sim, sky->x, sky->y);
    sim.step({});
    CHECK(sim.has_ability(game::kAbilitySkyWeapon));
    // La Lanza Solar dispara un orbe solar sin necesitar vencer primero al sub-boss.
    sim.step({.attack = true});
    CHECK(sim.arrows().size() == 1 && sim.arrows()[0].solar);
  }

  // Escupidor de Ácido (`acid_spitter`): dispara escupitajo verde ácido que saca 1 vida.
  {
    const auto* sp = scene.find_type("acid_spitter");
    CHECK(sp);
    // Dar 2 huevos para tener 2 HP y verificar que el ácido saca exactamente 1 vida (sin muerte instantánea).
    int eggs_picked = 0;
    for (const auto& e : scene.entities()) {
      if (e.type == "collectible" && eggs_picked < 2) {
        place(sim, e.x, e.y);
        sim.step({});
        ++eggs_picked;
      }
    }
    CHECK(sim.max_hp() >= 2 && sim.hp() >= 2);
    // Colocar al jugador frente al escupidor a ~90 px y esperar el escupitajo verde ácido.
    bool saw_acid = false;
    int hp_before = sim.hp();
    for (int f = 0; f < 240; ++f) {
      place(sim, sp->x - 88.f, sp->y - 8.f);
      sim.step({});
      for (const auto& fb : sim.fireballs()) {
        if (fb.kind == uint8_t(Sim::ProjectileKind::Acid)) {
          saw_acid = true;
          // Poner al jugador en la trayectoria del escupitajo para confirmar daño de 1 vida.
          place(sim, fb.x, fb.y);
          sim.step({});
          break;
        }
      }
      if (saw_acid && sim.hp() < hp_before) break;
    }
    CHECK(saw_acid);
    CHECK(sim.hp() == hp_before - 1);
  }

  // Lanzador de Bola Gomosa (`gum_thrower`): dispara bola fucsia que rebota contra el suelo.
  {
    const auto* gt = scene.find_type("gum_thrower");
    CHECK(gt);
    bool saw_gum = false;
    bool bounced = false;
    for (int f = 0; f < 300; ++f) {
      place(sim, gt->x - 95.f, gt->y - 8.f);
      sim.step({});
      for (const auto& fb : sim.fireballs()) {
        if (fb.kind == uint8_t(Sim::ProjectileKind::GumBall)) {
          saw_gum = true;
          if (fb.bounces < 3) bounced = true;
        }
      }
      if (saw_gum && bounced) break;
    }
    CHECK(saw_gum);
    CHECK(bounced);
  }

  // Pterosaurio (dinosaurio volador en copas): se puede derribar con la Lanza Solar.
  {
    int ptero_idx = -1;
    for (int i = 0; i < sim.bat_count(); ++i) {
      if (sim.bat(i).pterosaur) { ptero_idx = i; break; }
    }
    CHECK(ptero_idx >= 0);
    const int hp0 = sim.bat(ptero_idx).hp;
    for (int shot = 0; shot < 2; ++shot) {
      for (int w = 0; w < 30; ++w) {
        place(sim, sim.bat(ptero_idx).x - 28.f, sim.bat(ptero_idx).y);
        sim.step({.move_x = 1.f});
      }
      place(sim, sim.bat(ptero_idx).x - 20.f, sim.bat(ptero_idx).y);
      sim.step({.attack = true});
      for (int w = 0; w < 20 && !sim.arrows().empty(); ++w) {
        place(sim, sim.bat(ptero_idx).x - 60.f, sim.bat(ptero_idx).y - 30.f);
        sim.step({});
      }
    }
    CHECK(sim.bat(ptero_idx).hp < hp0);
  }

  // Fauna ambiental visible en FrameData sin dañar al jugador.
  place(sim, 48.f, 880.f);
  FrameData fv;
  game::build_world_frame(fv, scene, sim, 1.5f, false, false);
  CHECK(fv.sprite_count >= 2);

  // Sub-boss Pepe: 3 golpes desbloquean el arma base del héroe (kAbilityWeapon).
  CHECK(!sim.has_ability(game::kAbilityWeapon));
  int sub_idx = -1, dragon_idx = -1;
  for (int i = 0; i < sim.boss_count(); ++i) {
    if (sim.boss(i).subboss && sub_idx < 0) sub_idx = i;
    if (sim.boss(i).dragon) dragon_idx = i;
  }
  CHECK(sub_idx >= 0 && dragon_idx >= 0);
  CHECK(sim.boss(sub_idx).max_hits() == 3);
  CHECK(sim.boss(dragon_idx).max_hits() == 6);

  for (int hit = 0; hit < 3; ++hit) {
    for (int w = 0; w < 240 && (sim.boss(sub_idx).hurt > 0.f || sim.boss(sub_idx).phase != 0); ++w) {
      place(sim, 48.f, 880.f);
      sim.step({});
    }
    const auto& b = sim.boss(sub_idx);
    place(sim, b.x, b.y - b.height() - Sim::kPlayerRadius + 1.f, 2.f);
    for (int f = 0; f < 5 && sim.boss(sub_idx).hits == hit; ++f) sim.step({});
    CHECK(sim.boss(sub_idx).hits == hit + 1);
  }
  CHECK(sim.boss(sub_idx).defeated);
  CHECK(sim.has_ability(game::kAbilityWeapon));

  // Derrotar al Dragón Final del Acto III con 6 estocadas -> abre door_act3_exit -> goal.
  for (int hit = 0; hit < 6; ++hit) {
    for (int w = 0; w < 300 && (sim.boss(dragon_idx).hurt > 0.f || sim.boss(dragon_idx).phase != 0 ||
                                sim.hitstop_ticks() > 0); ++w) {
      place(sim, 6096.f, 880.f);
      sim.step({});
    }
    const auto& b = sim.boss(dragon_idx);
    place(sim, b.x - 26.f, b.y - 8.f);
    sim.step({.move_x = 1.f});
    place(sim, b.x - 24.f, b.y - 8.f);
    sim.step({.attack = true});
    CHECK(sim.boss(dragon_idx).hits == hit + 1);
  }
  CHECK(sim.boss(dragon_idx).defeated && sim.bosses_defeated());

  const auto* goal = scene.find_type("goal");
  CHECK(goal);
  place(sim, goal->x, goal->y);
  sim.step({});
  CHECK(sim.finished());

  std::printf("act3_e2e_test OK (5 arboles, Lanza Solar, %d acidos, %d gomosos, %d pterosaurios, %d dragones bg)\n",
              acid_spitters, gum_throwers, pterosaurs, dragons_bg);
  return 0;
}
