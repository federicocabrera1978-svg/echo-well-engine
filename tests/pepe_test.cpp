// Test sin GL: sub-boss Pepe ("boss_pepe") rodando girando por un plano inclinado,
// saltando para pisar, derrota en 3 pisotones, BossVictorySeq y FrameData.
#include "game/boss_victory.hpp"
#include "game/frame_view.hpp"
#include "game/hud.hpp"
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
using game::BossKind;
using game::BossVictoryDialog;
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
    std::fprintf(stderr, "uso: pepe_test <pepe.ewmap>\n");
    return 2;
  }
  Scene scene;
  std::string err;
  CHECK(scene.load(argv[1], err));
  Sim sim(scene);
  CHECK(sim.boss_count() == 1);
  CHECK(sim.boss(0).pepe && sim.boss(0).subboss);
  CHECK(sim.boss(0).max_hits() == Sim::kPepeHits);
  // Como sub-boss opcional, Pepe no bloquea bosses_defeated() de la meta principal.
  CHECK(sim.bosses_defeated());

  // Al inicio Pepe se arrastra con pulso de babosa siguiendo la pendiente, salta y genera onda de choque al caer.
  const float x0 = sim.boss(0).x;
  const float y0 = sim.boss(0).y;
  const float ang0 = sim.boss(0).angle;
  bool saw_slope_y_change = false;
  bool saw_jump = false;
  bool saw_shockwave = false;
  float min_dx = 1e9f, max_dx = 0.f;
  for (int i = 0; i < 240; ++i) {
    const float prev_x = sim.boss(0).x;
    const int prev_phase = sim.boss(0).phase;
    const int prev_dir = sim.boss(0).dir;
    sim.step({});
    if (prev_phase == 0 && sim.boss(0).phase == 0 && sim.boss(0).dir == prev_dir) {
      const float step_dx = std::fabs(sim.boss(0).x - prev_x);
      if (step_dx > 0.01f) {
        if (step_dx < min_dx) min_dx = step_dx;
        if (step_dx > max_dx) max_dx = step_dx;
      }
    }
    if (std::fabs(sim.boss(0).y - y0) > 1.f && sim.boss(0).phase == 0) saw_slope_y_change = true;
    if (sim.boss(0).phase == 2) saw_jump = true;
    if (!sim.fireballs().empty()) saw_shockwave = true;
  }
  CHECK(std::fabs(sim.boss(0).x - x0) > 1.f);
  CHECK(std::fabs(sim.boss(0).angle - ang0) > 1.f);
  CHECK(max_dx > min_dx * 1.8f);  // avance pulsante de babosa (contracción vs impulso)
  CHECK(saw_slope_y_change);
  CHECK(saw_jump);
  CHECK(saw_shockwave);

  // FrameData empaqueta kind=4 y giro de Pepe en boss_state.
  FrameData fv;
  game::build_world_frame(fv, scene, sim, 0.f, false, false);
  CHECK(fv.boss_count == 1);
  CHECK(std::fabs(fv.boss_state[0] - 4.f) < 1e-4f);
  CHECK(std::fabs(fv.boss_state[1]) >= 1.f);

  // Derrotar a Pepe con kPepeHits (3) golpes desde arriba desbloquea el arma del héroe (kAbilityWeapon).
  CHECK(Sim::kPepeHits == 3);
  CHECK(!sim.has_ability(game::kAbilityWeapon));
  for (int hit = 0; hit < Sim::kPepeHits; ++hit) {
    for (int w = 0; w < 300 && (sim.boss(0).hurt > 0.f || sim.boss(0).phase != 0); ++w) {
      place(sim, 296.f, 24.f);
      sim.step({});
    }
    CHECK(sim.boss(0).hurt <= 0.f);
    const auto& b = sim.boss(0);
    const float top = b.y - b.height();
    place(sim, b.x, top - Sim::kPlayerRadius + 1.f, 2.f);
    for (int f = 0; f < 5 && sim.boss(0).hits == hit; ++f) sim.step({});
    CHECK(sim.boss(0).hits == hit + 1);
  }
  CHECK(sim.boss(0).defeated);
  CHECK(sim.has_ability(game::kAbilityWeapon));
  CHECK(sim.victory_seq().active());

  // La secuencia CRT termina y dispara el diálogo de Pepe.
  BossVictoryDialog dlg;
  bool got_dlg = false;
  for (int i = 0; i < 320 && !got_dlg; ++i) {
    sim.step({});
    if (sim.victory_seq().poll_dialog(dlg)) got_dlg = true;
  }
  CHECK(got_dlg);
  CHECK(dlg.speaker == game::kVictoryPepeSpeaker);
  CHECK(game::story_speaker_valid(dlg.speaker));
  CHECK(game::story_text_valid(dlg.text));

  // Al vencerlo se abre la puerta linkeada.
  const auto* door = find_name(scene, "door_pepe");
  CHECK(door && door->active);

  std::printf("subboss_pepe OK (hits=%d, angle=%.2f)\n", sim.boss(0).hits, double(sim.boss(0).angle));
  return 0;
}
