// Test sin GL (Acto II, Episodios 4 a 7): valida ep4 (La Forja Apagada), ep5 (Viaducto de los Ecos),
// ep6 (Claustros de la Orden, presencia nivel 3) y ep7 (Aguja del Invierno 2x4 vertical con Los Gemelos).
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

static int verify_episode(const char* path, const char* exp_name, const char* exp_next,
                          int exp_w, int exp_h, int exp_presence, int exp_bosses,
                          float safe_x, float safe_y) {
  Scene scene;
  std::string err;
  CHECK(scene.load(path, err));
  CHECK(scene.map().header().map_w_chunks == exp_w && scene.map().header().map_h_chunks == exp_h);
  CHECK(scene.map().string_at(1) == exp_name);
  CHECK(game::next_campaign_map(exp_name) == exp_next);
  CHECK(!scene.dialogs().empty());
  for (const auto& d : scene.dialogs()) {
    std::string why;
    if (!game::story_speaker_valid(d.speaker, &why) || !game::story_text_valid(d.text, &why)) {
      std::fprintf(stderr, "Dialogo invalido en %s (%s): %s\n", exp_name, d.speaker.c_str(), why.c_str());
      return 1;
    }
  }

  // Anti-softlock en spawn y todos los checkpoints.
  for (const auto& e : scene.entities()) {
    if (e.type != "player_spawn" && e.type != "checkpoint") continue;
    Scene s_chk;
    CHECK(s_chk.load(path, err));
    Sim sim_chk(s_chk);
    place(sim_chk, e.x, e.y);
    for (int f = 0; f < 5; ++f) sim_chk.step({});
    CHECK(sim_chk.deaths() == 0);
  }

  Sim sim(scene);
  CHECK(sim.boss_count() == exp_bosses && !sim.bosses_defeated());
  CHECK(sim.collectible_total() == 1);

  FrameData fv;
  game::build_world_frame(fv, scene, sim, 0.f, false, false);
  CHECK(fv.hero_presence == exp_presence);
  CHECK(fv.player_squash_x >= game::hero_presence_scale(exp_presence) - 0.02f);

  // Recoger el coleccionable del episodio.
  for (const auto& e : scene.entities()) {
    if (e.type == "collectible") {
      place(sim, e.x, e.y);
      sim.step({});
    }
  }
  CHECK(sim.collected() == 1);

  // Derrotar a todos los bosses del episodio con pisotones.
  for (int bi = 0; bi < sim.boss_count(); ++bi) {
    const int needed = sim.boss(bi).max_hits();
    for (int hit = 0; hit < needed; ++hit) {
      for (int w = 0; w < 240 && (sim.boss(bi).hurt > 0.f || (sim.boss(bi).dragon && sim.boss(bi).phase == 2)); ++w) {
        place(sim, safe_x, safe_y);
        sim.step({});
      }
      for (int attempt = 0; attempt < 10 && sim.boss(bi).hits == hit; ++attempt) {
        const auto& b = sim.boss(bi);
        const float top = b.y - b.height();
        place(sim, b.x, top - Sim::kPlayerRadius + 1.5f, 3.f);
        sim.step({});
      }
      CHECK(sim.boss(bi).hits == hit + 1);
    }
    CHECK(sim.boss(bi).defeated);
  }
  CHECK(sim.bosses_defeated());

  const auto* goal = find_name(scene, "goal");
  CHECK(goal);
  place(sim, goal->x, goal->y);
  sim.step({});
  CHECK(sim.finished());
  return 0;
}

int main(int argc, char** argv) {
  if (argc < 5) {
    std::fprintf(stderr, "uso: act2_mid_test <ep4> <ep5> <ep6> <ep7>\n");
    return 2;
  }
  CHECK(verify_episode(argv[1], "ep4", "ep5", 6, 1, 2, 1, 1632.f, 152.f) == 0);
  CHECK(verify_episode(argv[2], "ep5", "ep6", 6, 1, 2, 1, 1632.f, 64.f) == 0);
  CHECK(verify_episode(argv[3], "ep6", "ep7", 6, 1, 3, 1, 1632.f, 152.f) == 0);
  CHECK(verify_episode(argv[4], "ep7", "ep8", 2, 4, 3, 2, 592.f, 176.f) == 0);
  std::printf("act2_ep4_to_ep7 OK (ep4, ep5, ep6, ep7)\n");
  return 0;
}
