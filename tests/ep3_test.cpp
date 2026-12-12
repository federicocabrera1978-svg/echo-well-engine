// Test sin GL (Acto II, Episodio 3): Los Acueductos Helados (ep3.ewmap).
// Verifica estructura 6x1, presencia evolutiva nivel 2 (Llama Viva), diálogos válidos,
// anti-softlock, flood_switch, gravity_flip, timed_switch, crystal, Sifón de Bronce y goal -> ep4.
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
    std::fprintf(stderr, "uso: ep3_test <ep3.ewmap>\n");
    return 2;
  }

  Scene scene;
  std::string err;
  CHECK(scene.load(argv[1], err));
  CHECK(scene.map().header().map_w_chunks == 6 && scene.map().header().map_h_chunks == 1);
  CHECK(scene.map().string_at(1) == "ep3");
  CHECK(game::next_campaign_map("ep3") == "ep4");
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
  CHECK(sim.boss_count() == 1 && sim.boss(0).sentinel);
  CHECK(sim.water().size() == 1);
  CHECK(sim.collectible_total() == 1);

  // Presencia evolutiva nivel 2 (Llama Viva) en ep3.
  FrameData fv;
  game::build_world_frame(fv, scene, sim, 0.f, false, false);
  CHECK(fv.hero_presence == 2);
  CHECK(fv.player_squash_x > 1.20f && fv.player_squash_y > 1.20f);

  // Recoger reliquias iniciales.
  for (const char* rname : {"rel_dj_ep3", "rel_dash_ep3"}) {
    const auto* e = find_name(scene, rname);
    CHECK(e);
    place(sim, e->x, e->y);
    sim.step({});
  }

  // Chunk 1: flood_switch sube el nivel del agua termal.
  {
    const float y0 = sim.water()[0].rest_y();
    const auto* sw = find_name(scene, "sw_ep3_flood");
    CHECK(sw);
    place(sim, sw->x, sw->y);
    sim.step({.interact = true});
    for (int f = 0; f < 60; ++f) sim.step({});
    CHECK(sim.water()[0].rest_y() < y0 - 10.f);
  }

  // Chunk 2: gravedad invertida + huevo en el techo + retorno a gravedad normal.
  {
    const auto* fu = find_name(scene, "flip_ep3_up");
    const auto* egg = find_name(scene, "egg_ep3");
    const auto* fd = find_name(scene, "flip_ep3_down");
    CHECK(fu && egg && fd);
    place(sim, fu->x, fu->y);
    sim.step({});
    CHECK(sim.gravity_flipped());
    place(sim, egg->x, egg->y);
    sim.step({});
    CHECK(sim.collected() == 1);
    place(sim, fd->x, fd->y);
    sim.step({});
    CHECK(!sim.gravity_flipped());
  }

  // Chunk 3 y 4: timed_switch y switch de válvula abren sus compuertas.
  CHECK(scene.door_blocks(151, 17) && scene.door_blocks(193, 17));
  for (const char* sw_name : {"sw_ep3_timed", "sw_ep3_valve"}) {
    const auto* sw = find_name(scene, sw_name);
    CHECK(sw);
    place(sim, sw->x, sw->y);
    sim.step({.interact = true});
  }
  for (int f = 0; f < 25; ++f) sim.step({});
  CHECK(!scene.door_blocks(151, 17) && !scene.door_blocks(193, 17));

  // Chunk 5: derrotar a boss_sifon (3 pisotones) -> abre door_ep3_exit -> goal.
  CHECK(scene.door_blocks(232, 17));
  for (int hit = 0; hit < Sim::kSentinelHits; ++hit) {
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

  std::printf("ep3_path OK (presence=%d, eggs=%d/1)\n", fv.hero_presence, sim.collected());
  return 0;
}
