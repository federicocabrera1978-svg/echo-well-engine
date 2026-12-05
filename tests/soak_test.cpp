// Test sin GL: soak con entradas aleatorias deterministas (QA 2026-12). Para cada mapa corre
// N pasos de Sim con teclas al azar (caminar, saltar, interactuar, cuerda, dash, R corto y largo)
// y verifica invariantes: posición finita, dentro del mapa (con margen) y sin crashear.
// Con -DEW_SANITIZE=ON (job `sanitizers`) detecta además UB / accesos fuera de rango.
//   soak_test MAP [MAP...]   (20 s por mapa en CI; subí kSteps para un soak largo en local)
#include "game/scene.hpp"
#include "game/sim.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

using namespace ew::game;

namespace {
struct Rng {  // xorshift32, determinista
  uint32_t s;
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  float unit() { return float(next() & 0xFFFFu) / 65535.f; }
  bool chance(float p) { return unit() < p; }
};
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return 2;
  int failures = 0;
  for (int a = 1; a < argc; ++a) {
    std::string err;
    Scene scene;
    if (!scene.load(argv[a], err)) {
      std::fprintf(stderr, "FAIL: no carga %s: %s\n", argv[a], err.c_str());
      return 1;
    }
    Sim sim(scene);
    sim.set_abilities(0xFu);  // todas las habilidades: máxima superficie de movimiento
    Rng rng{0x9E3779B9u ^ uint32_t(a * 7919)};
    Input in;
    float dir = 0;
    int dir_left = 0;
    const int kSteps = 60 * 20;  // 20 s simulados por mapa (barato bajo ASan en CI)
    const float margin = 64.f;
    for (int i = 0; i < kSteps; ++i) {
      if (dir_left-- <= 0) {
        dir = rng.chance(0.2f) ? 0.f : (rng.chance(0.5f) ? 1.f : -1.f);
        dir_left = 10 + int(rng.next() % 90);
      }
      in = {};
      in.move_x = dir;
      in.jump = rng.chance(0.04f);
      in.interact = rng.chance(0.02f);
      in.grab = rng.chance(0.02f);
      in.dash = rng.chance(0.02f);
      in.climb = rng.chance(0.3f) ? (rng.chance(0.5f) ? 1.f : -1.f) : 0.f;
      in.restart = rng.chance(0.002f);
      in.restart_full = rng.chance(0.0005f);
      sim.step(in);
      scene.follow(sim.player().pos.x, sim.player().pos.y, Sim::kDt);
      const float x = sim.player().pos.x, y = sim.player().pos.y;
      if (!std::isfinite(x) || !std::isfinite(y) || x < -margin || y < -margin ||
          x > float(scene.width_px()) + margin || y > float(scene.height_px()) + margin) {
        std::fprintf(stderr, "FAIL: %s paso %d: jugador fuera de rango (%.2f, %.2f)\n", argv[a], i, double(x),
                     double(y));
        ++failures;
        break;
      }
    }
    std::printf("soak %s: ok (%d pasos, muertes=%d)\n", argv[a], kSteps, sim.deaths());
  }
  return failures ? 1 : 0;
}
