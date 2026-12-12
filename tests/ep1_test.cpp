// Test sin GL (Acto II, Episodio 1): La Boca del Pozo (ep1.ewmap).
// Verifica estructura 6x1, presencia evolutiva nivel 1 (FrameData), diálogos válidos,
// anti-softlock en spawn/checkpoints, mecanismos (timed_switch, break_wall, crystal, switch),
// derrota del Guardia del Umbral y meta final conectada a ep2.
#include "game/campaign.hpp"
#include "game/frame_view.hpp"
#include "game/scene.hpp"
#include "game/sim.hpp"
#include "game/story.hpp"

#include <cmath>
#include <cstdio>
#include <string>

#define CHECK(c)                                                                \
  do {                                                                          \
    if (!(c)) {                                                                 \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);         \
      return 1;                                                                 \
    }                                                                           \
  } while (0)

using namespace ew;
using game::FrameData;
using game::Input;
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

static const game::Entity* find_name(const Scene& s, const char* name) {
  for (const auto& e : s.entities())
    if (e.name == name) return &e;
  return nullptr;
}

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "uso: ep1_test <ep1.ewmap>\n");
    return 2;
  }

  Scene scene;
  std::string err;
  CHECK(scene.load(argv[1], err));
  CHECK(scene.map().header().map_w_chunks == 6 && scene.map().header().map_h_chunks == 1);
  CHECK(scene.map().string_at(1) == "ep1");
  CHECK(game::next_campaign_map("ep1") == "ep2");
  CHECK(scene.dialogs().size() == 3);
  for (const auto& d : scene.dialogs()) {
    std::string why;
    CHECK(game::story_speaker_valid(d.speaker, &why));
    CHECK(game::story_text_valid(d.text, &why));
  }

  // Anti-softlock en spawn y todos los checkpoints.
  for (const auto& e : scene.entities()) {
    if (e.type != "player_spawn" && e.type != "checkpoint") continue;
    Scene s_chk;
    CHECK(s_chk.load(argv[1], err));
    Sim sim_chk(s_chk);
    place(sim_chk, e.x, e.y);
    for (int f = 0; f < 5; ++f) sim_chk.step({});
    CHECK(sim_chk.deaths() == 0);
  }

  Sim sim(scene);
  CHECK(sim.boss_count() == 1 && !sim.bosses_defeated());
  CHECK(sim.collectible_total() == 1);

  // Presencia visual evolutiva nivel 1 en ep1.
  FrameData fv;
  game::build_world_frame(fv, scene, sim, 0.f, false, false);
  CHECK(fv.hero_presence == 1);
  CHECK(fv.player_squash_x > 1.10f && fv.player_squash_y > 1.10f);

  // Recoger reliquias iniciales (Doble Salto y Dash).
  for (const char* rname : {"rel_dj_ep1", "rel_dash_ep1"}) {
    const auto* e = find_name(scene, rname);
    CHECK(e);
    place(sim, e->x, e->y);
    sim.step({});
  }
  CHECK(sim.has_ability(game::kAbilityDoubleJump | game::kAbilityDash));

  // Chunk 1: timed_switch abre door_ep1_gate.
  CHECK(scene.door_blocks(75, 17));
  {
    const auto* sw = find_name(scene, "sw_ep1_timed");
    CHECK(sw);
    place(sim, sw->x, sw->y);
    sim.step({.interact = true});
    for (int f = 0; f < 25; ++f) sim.step({});
    CHECK(!scene.door_blocks(75, 17));
  }

  // Chunk 2: Dash rompe brk_ep1.
  CHECK(scene.door_blocks(95, 17));
  {
    const auto* brk = find_name(scene, "brk_ep1");
    CHECK(brk);
    place(sim, brk->x - 10.f, brk->y + 12.f);
    sim.step({.move_x = 1.f, .dash = true});
    for (int f = 0; f < 8; ++f) sim.step({.move_x = 1.f});
    CHECK(!scene.door_blocks(95, 17));
  }

  // Chunk 3: cristal y huevo opcional.
  {
    const auto* cr = find_name(scene, "crystal_ep1");
    CHECK(cr && !cr->active);
    place(sim, cr->x - 10.f, cr->y + 4.f);
    for (int f = 0; f < 16; ++f) sim.step({});  // recarga cooldown dash
    sim.step({.move_x = 1.f, .dash = true});
    for (int f = 0; f < 8; ++f) sim.step({.move_x = 1.f});
    CHECK(find_name(scene, "crystal_ep1")->active);

    const auto* egg = find_name(scene, "egg_ep1");
    CHECK(egg);
    place(sim, egg->x, egg->y);
    sim.step({});
    CHECK(sim.collected() == 1);
  }

  // Chunk 4: sw_ep1_bridge abre door_ep1_bridge.
  CHECK(scene.door_blocks(192, 17));
  {
    const auto* sw = find_name(scene, "sw_ep1_bridge");
    CHECK(sw);
    place(sim, sw->x, sw->y);
    sim.step({.interact = true});
    for (int f = 0; f < 25; ++f) sim.step({});
    CHECK(!scene.door_blocks(192, 17));
  }

  // Chunk 5: derrotar a boss_umbral en 3 pisotones -> abre door_ep1_exit -> goal.
  CHECK(scene.door_blocks(232, 17));
  for (int hit = 0; hit < Sim::kBossHits; ++hit) {
    place(sim, 1632.f, 152.f);
    for (int w = 0; w < 120 && sim.boss(0).hurt > 0.f; ++w) sim.step({});
    const auto& b = sim.boss(0);
    const float top = b.y - b.height();
    place(sim, b.x, top - Sim::kPlayerRadius + 1.5f, 2.f);
    sim.step({});
    CHECK(sim.boss(0).hits == hit + 1);
  }
  CHECK(sim.bosses_defeated());
  for (int f = 0; f < 25; ++f) sim.step({});
  CHECK(!scene.door_blocks(232, 17));

  const auto* goal = find_name(scene, "goal");
  CHECK(goal);
  place(sim, goal->x, goal->y);
  sim.step({});
  CHECK(sim.finished());

  std::printf("ep1_path OK (presence=%d, eggs=%d/1)\n", fv.hero_presence, sim.collected());
  return 0;
}
