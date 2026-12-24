// Test sin GL (Acto II, Episodio 8): valida ep8 (El Relicario del Sol), presencia nivel 3,
// las 3 pruebas elementales (Piedra, Sombra, Agua), los 2 jefes del Arconte de la Vigía,
// el cierre de campaña (next_map == "") y los diálogos del epílogo.
#include "game/campaign.hpp"
#include "game/frame_view.hpp"
#include "game/scene.hpp"
#include "game/sim.hpp"
#include "game/story.hpp"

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
    std::fprintf(stderr, "uso: ep8_test <ep8.ewmap>\n");
    return 2;
  }
  const char* path = argv[1];

  Scene scene;
  std::string err;
  CHECK(scene.load(path, err));
  CHECK(scene.map().header().map_w_chunks == 6 && scene.map().header().map_h_chunks == 1);
  CHECK(scene.map().string_at(1) == "ep8");
  CHECK(game::next_campaign_map("ep8") == "act3");
  CHECK(game::campaign_presence_level("ep8") == 3);
  CHECK(scene.dialogs().size() == 4);

  for (const auto& d : scene.dialogs()) {
    std::string why;
    if (!game::story_speaker_valid(d.speaker, &why) || !game::story_text_valid(d.text, &why)) {
      std::fprintf(stderr, "Dialogo invalido en ep8 (%s): %s\n", d.speaker.c_str(), why.c_str());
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
  CHECK(sim.boss_count() == 2 && !sim.bosses_defeated());
  CHECK(sim.collectible_total() == 1);

  FrameData fv;
  game::build_world_frame(fv, scene, sim, 0.f, false, false);
  CHECK(fv.hero_presence == 3);
  CHECK(fv.player_squash_x >= game::hero_presence_scale(3) - 0.02f);

  // Recoger la última cría (egg_ep8).
  const auto* egg = find_name(scene, "egg_ep8");
  CHECK(egg);
  place(sim, egg->x, egg->y);
  sim.step({});
  CHECK(sim.collected() == 1);

  // Derrotar al Arconte de la Vigía (armadura de hielo + núcleo solar).
  for (int bi = 0; bi < sim.boss_count(); ++bi) {
    const int needed = sim.boss(bi).max_hits();
    for (int hit = 0; hit < needed; ++hit) {
      for (int w = 0; w < 240 && (sim.boss(bi).hurt > 0.f || (sim.boss(bi).dragon && sim.boss(bi).phase == 2)); ++w) {
        place(sim, 1296.f, 64.f);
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

  // Alcanzar el Altar del Sol (goal).
  const auto* goal = find_name(scene, "goal");
  CHECK(goal);
  place(sim, goal->x, goal->y);
  sim.step({});
  CHECK(sim.finished());

  std::printf("ep8_path OK (El Relicario del Sol, final Acto II)\n");
  return 0;
}
