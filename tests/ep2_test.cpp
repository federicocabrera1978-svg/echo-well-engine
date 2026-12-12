// Test sin GL (Acto II, Episodio 2): El Bosque de Escarcha (ep2.ewmap).
// Verifica estructura 6x1, presencia nivel 1, diálogos válidos, anti-softlock,
// mecanismos (crystal, break_wall, timed_switch) y derrota de Pepe de la Ventisca -> door_ep2_exit -> goal.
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
    std::fprintf(stderr, "uso: ep2_test <ep2.ewmap>\n");
    return 2;
  }

  Scene scene;
  std::string err;
  CHECK(scene.load(argv[1], err));
  CHECK(scene.map().header().map_w_chunks == 6 && scene.map().header().map_h_chunks == 1);
  CHECK(scene.map().string_at(1) == "ep2");
  CHECK(game::next_campaign_map("ep2") == "ep3");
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
  CHECK(sim.boss_count() == 1 && sim.boss(0).pepe);
  CHECK(sim.collectible_total() == 1);

  FrameData fv;
  game::build_world_frame(fv, scene, sim, 0.f, false, false);
  CHECK(fv.hero_presence == 1);
  CHECK(fv.player_squash_x > 1.10f && fv.player_squash_y > 1.10f);

  // Recoger reliquias iniciales.
  for (const char* rname : {"rel_dj_ep2", "rel_dash_ep2"}) {
    const auto* e = find_name(scene, rname);
    CHECK(e);
    place(sim, e->x, e->y);
    sim.step({});
  }
  CHECK(sim.has_ability(game::kAbilityDoubleJump | game::kAbilityDash));

  // Chunk 2: Dash rompe brk_ep2 y recogemos egg_ep2.
  CHECK(scene.door_blocks(96, 17));
  {
    const auto* brk = find_name(scene, "brk_ep2");
    CHECK(brk);
    place(sim, brk->x - 10.f, brk->y + 12.f);
    sim.step({.move_x = 1.f, .dash = true});
    for (int f = 0; f < 8; ++f) sim.step({.move_x = 1.f});
    CHECK(!scene.door_blocks(96, 17));

    const auto* egg = find_name(scene, "egg_ep2");
    CHECK(egg);
    place(sim, egg->x, egg->y);
    sim.step({});
    CHECK(sim.collected() == 1);
  }

  // Chunk 3: timed_switch abre door_ep2_gate.
  CHECK(scene.door_blocks(155, 17));
  {
    const auto* sw = find_name(scene, "sw_ep2_timed");
    CHECK(sw);
    place(sim, sw->x, sw->y);
    sim.step({.interact = true});
    for (int f = 0; f < 25; ++f) sim.step({});
    CHECK(!scene.door_blocks(155, 17));
  }

  // Chunk 5: derrotar a Pepe de la Ventisca en 3 pisotones -> abre door_ep2_exit -> goal.
  CHECK(scene.door_blocks(232, 17));
  for (int hit = 0; hit < Sim::kPepeHits; ++hit) {
    place(sim, 1632.f, 152.f);
    for (int w = 0; w < 240 && (sim.boss(0).hurt > 0.f || sim.boss(0).phase != 0); ++w) sim.step({});
    CHECK(sim.boss(0).hurt <= 0.f);
    const auto& b = sim.boss(0);
    const float top = b.y - b.height();
    place(sim, b.x + float(b.dir) * 4.f, top - Sim::kPlayerRadius - 2.f, 2.f);
    for (int f = 0; f < 10 && sim.boss(0).hits == hit; ++f) sim.step({});
    CHECK(sim.boss(0).hits == hit + 1);
  }
  CHECK(sim.boss(0).defeated);
  for (int f = 0; f < 25; ++f) sim.step({});
  CHECK(!scene.door_blocks(232, 17));

  const auto* goal = find_name(scene, "goal");
  CHECK(goal);
  place(sim, goal->x, goal->y);
  sim.step({});
  CHECK(sim.finished());

  std::printf("ep2_path OK (presence=%d, pepe_hits=%d, eggs=%d/1)\n", fv.hero_presence, sim.boss(0).hits, sim.collected());
  return 0;
}
