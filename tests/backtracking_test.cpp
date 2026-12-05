// Test sin GL del pase de backtracking de world.ewmap (tools/gen_world.py, `add_backtracking`).
// Cada atajo/secreto se prueba "de verdad" con la simulación: SIN la habilidad requerida ninguna de las
// secuencias de entrada probadas llega; CON ella alguna sí. Además: lore de los huevos con el tono de la
// historia, Ecos de la Vigía en el Diario, persistencia en save.ewsv y R largo.
#include "game/hud.hpp"
#include "game/minimap.hpp"
#include "game/save.hpp"
#include "game/sim.hpp"
#include "game/story.hpp"

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#define CHECK(c)                                                                \
  do {                                                                          \
    if (!(c)) {                                                                 \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);         \
      return 1;                                                                 \
    }                                                                           \
  } while (0)

using namespace ew;
using game::Input;
using game::Scene;
using game::Sim;

static void place(Sim& s, float x, float y) {
  auto& p = s.world().points()[s.player_index()];
  p.pos = p.prev = {x, y};
  p.force = {};
  p.grounded = false;
  s.scene().follow(x, y);
}

static game::Entity* find_name(Scene& s, const char* n) {
  for (auto& e : s.entities_mut())
    if (e.name == n) return &e;
  return nullptr;
}

static int find_idx(const Scene& s, const char* n) {
  for (std::size_t i = 0; i < s.entities().size(); ++i)
    if (s.entities()[i].name == n) return int(i);
  return -1;
}

// Busca una secuencia de entradas simple que cumpla `goal`: parte de (x0, y0) apoyado, salta a los `j1` frames,
// vuelve a saltar (o embiste) a los `j2` frames y cambia de dirección a los `turn` frames. Devuelve true si
// alguna combinación llega. Con kAbilityDoubleJump el segundo salto es aéreo; sin ella no hace nada.
struct Attempt {
  float x0, y0;
  float dir_a, dir_b;  // dirección antes / después de `turn`
  int j1_min, j1_max, j2_min, j2_max, turn_min, turn_max;
  int frames;
  bool use_dash = false;  // el segundo botón es dash en vez de salto
};

static bool search_reach(Scene& scene, uint32_t abilities, const Attempt& a,
                         const std::function<bool(const Sim&)>& goal) {
  for (int j1 = a.j1_min; j1 <= a.j1_max; j1 += 4) {
    for (int j2 = a.j2_min; j2 <= a.j2_max; j2 += 4) {
      for (int turn = a.turn_min; turn <= a.turn_max; turn += 6) {
        Sim sim(scene);
        sim.reset();  // misma escena en cada intento: entidades y minimapa limpios
        if (abilities) sim.grant_ability(abilities);
        place(sim, a.x0, a.y0);
        for (int i = 0; i < 20; ++i) sim.step({});  // asentarse
        for (int i = 0; i < a.frames; ++i) {
          Input in;
          in.move_x = i < turn ? a.dir_a : a.dir_b;
          if (i == j1) in.jump = true;
          if (i == j2) {
            if (a.use_dash) in.dash = true;
            else in.jump = true;
          }
          sim.step(in);
          if (goal(sim)) return true;
        }
      }
    }
  }
  return false;
}

int main() {
  Scene scene;
  std::string err;
  CHECK(scene.load(EW_BT_WORLD_MAP, err));

  // --- Estructura: los ecos son lore al final del mapa; los 8 huevos y el prefijo legacy no cambian ---
  {
    const auto echoes = game::compute_echoes(scene);
    CHECK(echoes.total >= 1 && echoes.found == 0);
    Sim sim(scene);
    CHECK(sim.collectible_total() == 8);
    for (std::size_t i = 0; i < scene.entities().size(); ++i) {
      const auto& e = scene.entities()[i];
      if (e.name.rfind("eco_", 0) == 0) {
        CHECK(e.type == "lore" && i >= 130);  // al final: no mueve los índices de los saves viejos
      }
    }
    // Todos los diálogos de ecos respetan el tono de la historia (calabozos y dragones) y la fuente.
    int eco_dialogs = 0;
    for (const auto& d : scene.dialogs()) {
      if (d.entity >= scene.entities().size() || scene.entities()[d.entity].name.rfind("eco_", 0) != 0) continue;
      ++eco_dialogs;
      std::string why;
      CHECK(game::story_speaker_valid(d.speaker, &why));
      CHECK(game::story_text_valid(d.text, &why));
    }
    CHECK(eco_dialogs == echoes.total);
  }

  // --- 1) Doble Salto: Eco de la Primera Nidada en la repisa alta del cuarto inicial (0,0) ---
  {
    const int eidx = find_idx(scene, "eco_primera_nidada");
    CHECK(eidx >= 0);
    auto* eco = &scene.entities_mut()[std::size_t(eidx)];
    // La repisa (tiles x=6..11, y=13) está a 56 px del piso: la superficie es y=104.
    CHECK(scene.solid_tile(6, 13) && scene.solid_tile(11, 13) && !scene.solid_tile(12, 13) && !scene.solid_tile(5, 13));
    CHECK(eco->x >= 48.f && eco->x < 96.f && eco->y < 104.f);

    const Attempt att{36.f, 156.f, 0.f, 1.f, 4, 16, 6, 40, 4, 40, 110};
    // "Sobre la repisa": apoyado en ella (centro por encima de su superficie) y dentro de su ancho.
    const auto on_ledge = [](const Sim& s) {
      return s.player().grounded && s.player().pos.y < 104.f && s.player().pos.x > 48.f && s.player().pos.x < 96.f;
    };
    // Con todas las habilidades MENOS el Doble Salto, ninguna secuencia llega.
    CHECK(!search_reach(scene, game::kAbilityAll & ~game::kAbilityDoubleJump, att, on_ledge));
    // Con Doble Salto alguna secuencia llega.
    CHECK(search_reach(scene, game::kAbilityDoubleJump, att, on_ledge));

    // Arriba se lee el eco: cuenta en el Diario, persiste en el save y se limpia con R largo.
    Sim sim(scene);
    sim.reset();
    sim.grant_ability(game::kAbilityDoubleJump);
    place(sim, eco->x, eco->y);
    for (int i = 0; i < 20; ++i) sim.step({});
    CHECK(sim.player().grounded && sim.player().pos.y < 104.f);
    { Input act; act.interact = true; sim.step(act); }
    CHECK(eco->active);
    CHECK(sim.take_dialog() >= 0);
    CHECK(game::compute_echoes(scene).found == 1);

    const auto txt = game::journal_text(sim.hero(), {}, 0u, 0, sim.abilities(), false, 0, 0, 0, false, 1, 4);
    CHECK(txt[2].find("ECOS 1/4") != std::string::npos);

    const auto bytes = game::encode_save(game::capture_save(sim));
    game::SaveData d;
    CHECK(game::decode_save(bytes.data(), bytes.size(), d) == game::SaveError::None);
    sim.reset();  // la misma escena: se limpia y se restaura desde el save (apply_save la reinicia)
    CHECK(!eco->active && game::compute_echoes(scene).found == 0);
    CHECK(game::apply_save(sim, d) == game::SaveError::None);
    CHECK(find_name(scene, "eco_primera_nidada")->active && game::compute_echoes(scene).found == 1);
    sim.reset();
    CHECK(!find_name(scene, "eco_primera_nidada")->active && game::compute_echoes(scene).found == 0);
  }

  std::puts("backtracking_test OK");
  return 0;
}
