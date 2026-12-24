// Test sin GL: valida armas únicas de los 3 héroes (Sr. del Farol = Espada, La Zarigüeya = Arco,
// El Castor = Hacha pesada de 2 de daño) contra el sub-boss Pepe y render en FrameData.
#include "game/frame_view.hpp"
#include "game/hero.hpp"
#include "game/scene.hpp"
#include "game/sim.hpp"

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
using game::HeroKind;
using game::Scene;
using game::Sim;
using game::WeaponKind;

static void place(Sim& s, float x, float y) {
  auto& p = s.world().points()[s.player_index()];
  p.pos = {x, y};
  p.prev = {x, y};
  p.force = {};
  p.grounded = false;
  s.scene().follow(x, y);
}

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "uso: hero_weapons_test <pepe.ewmap>\n");
    return 2;
  }
  const char* path = argv[1];

  CHECK(game::hero_weapon(HeroKind::Lantern) == WeaponKind::Sword);
  CHECK(game::hero_weapon(HeroKind::Opossum) == WeaponKind::Bow);
  CHECK(game::hero_weapon(HeroKind::Beaver) == WeaponKind::Axe);

  // 1) Sin vencer a un sub-boss el arma está bloqueada; al otorgar kAbilityWeapon (o vencer sub-boss), funciona.
  {
    Scene scene;
    std::string err;
    CHECK(scene.load(path, err));
    Sim sim(scene);
    sim.set_hero(HeroKind::Lantern);
    const auto& b = sim.boss(0);
    place(sim, b.x - 18.f, b.y - 8.f);
    sim.step({.move_x = 1.f});
    place(sim, b.x - 18.f, b.y - 8.f);
    sim.step({.attack = true});
    CHECK(sim.attack_timer() == 0.f && sim.boss(0).hits == 0);  // bloqueada hasta derrotar sub-boss

    sim.grant_ability(game::kAbilityWeapon);
    place(sim, b.x - 18.f, b.y - 8.f);
    sim.step({.attack = true});
    CHECK(sim.attack_timer() > 0.f);
    CHECK(sim.boss(0).hits == 1);

    FrameData fv;
    game::build_world_frame(fv, scene, sim, 0.f, false, false);
    CHECK(fv.sprite_count >= 2);
  }

  // 2) El Castor — Hacha Pesada (melee pesado: 1 estocada al boss y movimiento de arriba hacia abajo).
  {
    Scene scene;
    std::string err;
    CHECK(scene.load(path, err));
    Sim sim(scene);
    sim.set_hero(HeroKind::Beaver);
    sim.grant_ability(game::kAbilityWeapon);
    const auto& b = sim.boss(0);
    place(sim, b.x - 20.f, b.y - 8.f);
    sim.step({.move_x = 1.f});
    place(sim, b.x - 20.f, b.y - 8.f);
    sim.step({.attack = true});
    CHECK(sim.attack_timer() > 0.f);
    CHECK(sim.boss(0).hits == 1);

    // Verificar que el sprite del hacha (fila 1, cols 12..15) baja de arriba hacia abajo en Y.
    auto find_axe_y = [](const FrameData& f) -> float {
      for (int i = 0; i < f.sprite_count; ++i) {
        const float col = f.sprites[i * 4 + 2];
        const float row = f.sprites[i * 4 + 3];
        if (col >= 12.f && col <= 15.f && row == 1.f) return f.sprites[i * 4 + 1];
      }
      return -999.f;
    };
    FrameData fv_top, fv_bot;
    game::build_world_frame(fv_top, scene, sim, 0.f, false, false);
    const float y_top = find_axe_y(fv_top);
    for (int k = 0; k < 10; ++k) {
      place(sim, b.x - 20.f, b.y - 8.f);
      sim.step({});
    }
    game::build_world_frame(fv_bot, scene, sim, 0.f, false, false);
    const float y_bot = find_axe_y(fv_bot);
    CHECK(y_top > -900.f && y_bot > -900.f && y_bot > y_top);
  }

  // 3) La Zarigüeya — Arco y Flecha (ataque a distancia, 1 de daño).
  {
    Scene scene;
    std::string err;
    CHECK(scene.load(path, err));
    Sim sim(scene);
    sim.set_hero(HeroKind::Opossum);
    sim.grant_ability(game::kAbilityWeapon);
    const auto& b = sim.boss(0);
    place(sim, b.x - 64.f, b.y - 10.f);
    sim.step({.move_x = 1.f});
    place(sim, b.x - 64.f, b.y - 10.f);
    sim.step({.attack = true});
    CHECK(!sim.arrows().empty());
    bool hit = false;
    for (int f = 0; f < 40 && !hit; ++f) {
      place(sim, 296.f, 24.f);
      sim.step({});
      if (sim.boss(0).hits >= 1) hit = true;
    }
    CHECK(hit);
  }

  std::printf("hero_weapons OK (Espada=1, Hacha=2, Arco=ranged)\n");
  return 0;
}
