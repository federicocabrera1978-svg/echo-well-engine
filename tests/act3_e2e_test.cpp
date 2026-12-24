// Test E2E sin GL del Acto III: La Superficie (mundo abierto 20x5 = 100 zonas).
// Valida: 100 zonas con tema `superficie`, 100 Pepe-lings (1 por zona), fauna ambiental
// (panteras y elefantes), sub-boss Pepe de 3 estocadas que desbloquea el arma, jefe final
// Dragón de 6 estocadas, 5 easter eggs secretos y cierre en meta.
#include "game/campaign.hpp"
#include "game/frame_view.hpp"
#include "game/lighting.hpp"
#include "game/scene.hpp"
#include "game/sim.hpp"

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

  Sim sim(scene);
  // 100 Pepe-lings (1 por zona), fauna ambiental (panteras y elefantes), 5 huevos easter egg.
  int pepe_lings = 0;
  for (int i = 0; i < sim.imp_count(); ++i)
    if (sim.imp(i).pepe_ling) ++pepe_lings;
  CHECK(pepe_lings == 100);
  CHECK(sim.collectible_total() == 5);

  int panthers = 0, elephants = 0;
  for (const auto& e : scene.entities()) {
    if (e.type == "wildlife_panther") ++panthers;
    if (e.type == "wildlife_elephant") ++elephants;
  }
  CHECK(panthers >= 8 && elephants >= 8);

  // Fauna ambiental visible en FrameData sin dañar al jugador.
  FrameData fv;
  game::build_world_frame(fv, scene, sim, 1.5f, false, false);
  CHECK(fv.sprite_count >= 2);

  // Sub-boss Pepe: 3 golpes desbloquean el arma del héroe (kAbilityWeapon).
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

  // Derrotar al Dragón Final del Acto III con 6 estocadas de espada -> abre door_act3_exit -> goal.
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

  std::printf("act3_e2e_test OK (100 zonas, 100 Pepe-lings, %d panteras, %d elefantes)\n", panthers, elephants);
  return 0;
}
