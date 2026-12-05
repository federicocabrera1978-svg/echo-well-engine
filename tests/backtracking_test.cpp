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

  // --- 2) Dash: Atajo de las Brasas, Archivo (7,3) -> alcoba cerrada en Catacumbas (7,2) ---
  {
    Scene& sc = scene;  // misma escena para todo el test; cada Sim la reinicia con reset()
    auto* brk = find_name(sc, "brk_brasa");
    auto* elev = find_name(sc, "elev_brasa");
    auto* owd = find_name(sc, "owd_brasa");
    auto* eco = find_name(sc, "eco_brasa");
    CHECK(brk && elev && owd && eco);
    CHECK(brk->type == "break_wall" && elev->type == "elevator" && owd->type == "one_way_door" && eco->type == "lore");
    // Todo lo nuevo va al final del mapa (índices estables para los saves viejos).
    for (const char* n : {"brk_brasa", "elev_brasa", "owd_brasa", "eco_brasa"}) CHECK(find_idx(sc, n) >= 130);

    // La columna tx=312 está sellada de punta a punta: nicho de (7,3) (muro + brk_brasa) y alcoba de (7,2)
    // (muro + owd_brasa). Sin romper el muro ni abrir la puerta no hay forma de pasar, ni trepando.
    for (int ty = 49; ty <= 88; ++ty) CHECK(sc.solid_tile(312, ty));
    CHECK(sc.solid_tile(313, 66) == true && sc.solid_tile(314, 68) && !sc.solid_tile(316, 67));  // hueco solo en 315..317

    // 2a) Sin Dash (con todas las demás habilidades) no se rompe el muro ni se entra al nicho: ni embistiendo.
    {
      const Attempt att{2440.f, 708.f, 1.f, 1.f, 4, 20, 6, 40, 4, 4, 140, true};
      const auto in_nook = [](const Sim& s) { return s.player().pos.x > 2504.f; };
      CHECK(!search_reach(sc, game::kAbilityAll & ~game::kAbilityDash, att, in_nook));
      CHECK(!brk->active);
      // Con Dash (y solo con Dash) la misma secuencia sí rompe el muro y entra.
      CHECK(search_reach(sc, game::kAbilityDash, att, in_nook));
    }

    // 2b) Con Dash: romper el muro, llamar al ascensor, subir y abrir la alcoba desde adentro.
    Sim sim(sc);
    sim.reset();
    sim.grant_ability(game::kAbilityDash);
    place(sim, 2450.f, 708.f);
    for (int i = 0; i < 20; ++i) sim.step({});
    CHECK(sim.player().grounded);
    for (int i = 0; i < 40 && !brk->active; ++i) {
      Input in;
      in.move_x = 1.f;
      in.dash = (i == 3);
      sim.step(in);
    }
    CHECK(brk->active && !sc.solid_tile(312, 87));
    for (int i = 0; i < 80 && sim.player().pos.x < 2510.f; ++i) sim.step({1.f});
    CHECK(sim.player().pos.x >= 2509.f && sim.deaths() == 0);
    // Llamar al ascensor (que espera arriba, tapando el hueco de la alcoba) desde el costado del eje.
    place(sim, 2514.f, 708.f);
    for (int i = 0; i < 10; ++i) sim.step({});
    { Input act; act.interact = true; sim.step(act); }
    int emi = -1;
    for (int i = 0; i < sim.mover_count(); ++i)
      if (sim.mover(i).ent == std::size_t(find_idx(sc, "elev_brasa"))) emi = i;
    CHECK(emi >= 0);
    bool down = false;
    for (int i = 0; i < 400 && !down; ++i) {
      sim.step({});
      down = std::fabs(sim.mover(emi).y - 704.f) < 0.05f;
    }
    CHECK(down && sim.deaths() == 0);
    // Subirse y llegar a la alcoba.
    for (int i = 0; i < 60 && sim.ridden() != emi; ++i) {
      Input in;
      in.move_x = (i < 8) ? 1.f : 0.f;  // se suelta la dirección en el aire para caer sobre la plataforma
      in.jump = (i == 0);  // el ascensor abajo queda a un escalón (8 px) sobre el piso
      sim.step(in);
    }
    CHECK(sim.ridden() == emi);
    bool up = false;
    for (int i = 0; i < 500 && !up; ++i) {
      sim.step({});
      up = std::fabs(sim.mover(emi).y - 528.f) < 0.05f;
    }
    CHECK(up && sim.deaths() == 0);
    CHECK(sc.chunk_x() == 7 && sc.chunk_y() == 2);
    // Alcoba: leer el eco y abrir owd_brasa empujando hacia la izquierda; la sala principal queda conectada.
    place(sim, 2514.f, 524.f);
    for (int i = 0; i < 10; ++i) sim.step({});
    { Input act; act.interact = true; sim.step(act); }
    CHECK(eco->active && sim.take_dialog() >= 0);
    CHECK(!owd->active);
    for (int i = 0; i < 80 && sim.player().pos.x > 2488.f; ++i) sim.step({-1.f});
    CHECK(owd->active && sim.player().pos.x < 2490.f && sim.deaths() == 0);
    CHECK(game::compute_echoes(sc).found == 1);  // solo este eco (la escena es nueva)

    // Sin trampas: con la alcoba abierta se puede llamar al ascensor desde el borde este del eje (si quedó abajo),
    // subirse, bajar otra vez y salir del nicho por el muro roto.
    place(sim, 2547.f, 524.f);
    for (int i = 0; i < 10; ++i) sim.step({});
    { Input act; act.interact = true; sim.step(act); }
    bool at_top = false;
    for (int i = 0; i < 500 && !at_top; ++i) {
      sim.step({});
      at_top = std::fabs(sim.mover(emi).y - 528.f) < 0.05f;
    }
    CHECK(at_top && sim.deaths() == 0);
    for (int i = 0; i < 40 && sim.ridden() != emi; ++i) sim.step({-1.f});
    CHECK(sim.ridden() == emi);
    bool down2 = false;
    for (int i = 0; i < 500 && !down2; ++i) {
      sim.step({});
      down2 = std::fabs(sim.mover(emi).y - 704.f) < 0.05f;
    }
    CHECK(down2 && sim.deaths() == 0);
    // Con el ascensor abajo el hueco queda abierto dentro de la alcoba: caer es seguro (aterriza sobre la plataforma).
    place(sim, 2532.f, 520.f);
    float max_y = 0.f;
    for (int i = 0; i < 120; ++i) {
      sim.step({});
      max_y = std::fmax(max_y, sim.player().pos.y);
    }
    CHECK(sim.deaths() == 0 && max_y > 690.f);  // llegó abajo sin morir (y el ascensor lo vuelve a subir)
    // Y se sale del nicho por el muro roto hacia el Archivo.
    place(sim, 2514.f, 708.f);
    for (int i = 0; i < 10; ++i) sim.step({});
    for (int i = 0; i < 160 && sim.player().pos.x > 2480.f; ++i) sim.step({-1.f});
    CHECK(sim.player().pos.x < 2480.f && sim.deaths() == 0);

    // Persistencia: el muro roto, la puerta y el eco vuelven con el save; R largo los limpia.
    const auto bytes = game::encode_save(game::capture_save(sim));
    game::SaveData d;
    CHECK(game::decode_save(bytes.data(), bytes.size(), d) == game::SaveError::None);
    sim.reset();
    CHECK(!brk->active && !owd->active && !eco->active && sc.solid_tile(312, 87));
    CHECK(game::apply_save(sim, d) == game::SaveError::None);
    CHECK(brk->active && owd->active && eco->active && !sc.solid_tile(312, 87));
    sim.reset();
    CHECK(!brk->active && !owd->active && sc.solid_tile(312, 87));
  }

  // --- 3) Trepar: Torre de las Garras, repisa (tx=24..29, ty=4) en el cuarto inicial (0,0) ---
  {
    auto* eco = find_name(scene, "eco_garras");
    CHECK(eco && eco->type == "lore" && find_idx(scene, "eco_garras") >= 130);
    // Estructura: chimenea libre en tx=20..22 entre el muro viejo (tx=19, hasta ty=15) y el pilar nuevo (tx=23, ty=4..16);
    // 3 tiles libres abajo para entrar; repisa a 128 px del piso (superficie y=32).
    for (int ty = 1; ty <= 19; ++ty) {
      CHECK(!scene.solid_tile(20, ty) && !scene.solid_tile(21, ty) && !scene.solid_tile(22, ty));
    }
    for (int ty = 1; ty <= 15; ++ty) CHECK(scene.solid_tile(19, ty));
    for (int ty = 4; ty <= 16; ++ty) CHECK(scene.solid_tile(23, ty));
    CHECK(!scene.solid_tile(23, 17) && !scene.solid_tile(23, 19));
    for (int tx = 24; tx <= 29; ++tx) CHECK(scene.solid_tile(tx, 4) && !scene.solid_tile(tx, 3));
    CHECK(eco->x >= 192.f && eco->x < 240.f && eco->y < 32.f);

    const auto on_loft = [](const Sim& s) {
      return s.player().grounded && s.player().pos.y < 32.f && s.player().pos.x > 192.f && s.player().pos.x < 240.f;
    };
    // Subida "de verdad": desde el piso, alterna las paredes saltando cada `period` frames al tocar el muro.
    const auto climb = [&](uint32_t abilities, int period) {
      Sim sim(scene);
      sim.reset();
      if (abilities) sim.grant_ability(abilities);
      place(sim, 172.f, 156.f);
      for (int i = 0; i < 15; ++i) sim.step({});
      { Input j; j.jump = true; j.move_x = 1.f; sim.step(j); }
      int push_dir = 1;
      for (int i = 0; i < 420; ++i) {
        Input in;
        if (sim.player().pos.y < 40.f) {
          in.move_x = 1.f;  // arriba: hacia la repisa
        } else {
          in.move_x = float(push_dir);
          const bool touch_r = push_dir > 0 && sim.player().pos.x >= 179.f;
          const bool touch_l = push_dir < 0 && sim.player().pos.x <= 165.f;
          if ((touch_r || touch_l) && (i % period == 0)) {
            in.jump = true;
            push_dir = -push_dir;
          }
        }
        sim.step(in);
        if (on_loft(sim)) return true;
      }
      return false;
    };
    bool ok = false;
    for (int period : {7, 8, 9, 10, 11, 12, 13}) ok = ok || climb(game::kAbilityWallClimb, period);
    CHECK(ok);
    // Sin Trepar (con todas las demas habilidades) ninguna variante llega, ni con doble salto + dash desde la azotea
    // de la sala del Pozo (la unica superficie cercana a una altura parecida).
    const uint32_t no_wc = game::kAbilityAll & ~game::kAbilityWallClimb;
    for (int period : {7, 8, 9, 10, 11, 12, 13}) CHECK(!climb(no_wc, period));
    for (bool dash : {false, true}) {
      Attempt att{408.f, 56.f, -1.f, -1.f, 2, 24, 8, 48, 4, 4, 120, dash};
      CHECK(!search_reach(scene, no_wc, att, on_loft));
    }

    // Arriba se lee el eco; persiste en el save y se limpia con R largo (y queda un solo eco leido).
    Sim sim(scene);
    sim.reset();
    sim.grant_ability(game::kAbilityWallClimb);
    place(sim, eco->x, eco->y);
    for (int i = 0; i < 20; ++i) sim.step({});
    CHECK(sim.player().grounded && sim.player().pos.y < 32.f);
    { Input act; act.interact = true; sim.step(act); }
    CHECK(eco->active && sim.take_dialog() >= 0 && game::compute_echoes(scene).found == 1);
    const auto bytes = game::encode_save(game::capture_save(sim));
    game::SaveData d;
    CHECK(game::decode_save(bytes.data(), bytes.size(), d) == game::SaveError::None);
    sim.reset();
    CHECK(!eco->active);
    CHECK(game::apply_save(sim, d) == game::SaveError::None);
    CHECK(eco->active && game::compute_echoes(scene).found == 1);
    sim.reset();
    CHECK(!eco->active && game::compute_echoes(scene).found == 0);
  }

  // --- 4) Farol Revelador: Escalera Espectral -> repisa de la Esclusa Olvidada (0,3), superficie y=592 ---
  {
    auto* eco = find_name(scene, "eco_farol");
    CHECK(eco && eco->type == "lore" && find_idx(scene, "eco_farol") >= 130);
    const char* steps[3] = {"rb_farol_a", "rb_farol_b", "rb_farol_c"};
    for (const char* n : steps) {
      const int i = find_idx(scene, n);
      CHECK(i >= 130 && scene.entities()[std::size_t(i)].type == "reveal_block");
    }
    // La repisa esta a la vista (solida), a 120 px del piso (y=712) y con aire encima.
    for (int tx = 36; tx <= 38; ++tx) CHECK(scene.solid_tile(tx, 74) && !scene.solid_tile(tx, 73) && !scene.solid_tile(tx, 70));
    CHECK(scene.solid_tile(30, 89) && !scene.solid_tile(32, 85) && !scene.solid_tile(36, 81));  // los pasos no son terreno fijo
    CHECK(eco->x >= 288.f && eco->x < 312.f && eco->y < 592.f);

    const auto on_ledge = [](const Sim& s) {
      return s.player().grounded && s.player().pos.y < 592.f && s.player().pos.x > 288.f && s.player().pos.x < 312.f;
    };
    // a) Sin el Farol (con todas las demas habilidades) ningun salto/dash llega a la repisa desde el piso.
    const uint32_t no_reveal = game::kAbilityAll & ~game::kAbilityReveal;
    for (bool dash : {false, true}) {
      Attempt att{246.f, 704.f, 1.f, 1.f, 2, 24, 6, 48, 4, 4, 140, dash};
      CHECK(!search_reach(scene, no_reveal, att, on_ledge));
      Attempt att2{300.f, 704.f, -1.f, -1.f, 2, 24, 6, 48, 4, 4, 140, dash};
      CHECK(!search_reach(scene, no_reveal, att2, on_ledge));
      Attempt att3{296.f, 704.f, 0.f, -1.f, 2, 18, 6, 48, 8, 26, 140, dash};  // saltar quieto y recien despues avanzar
      CHECK(!search_reach(scene, no_reveal, att3, on_ledge));
    }
    {  // y los bloques son fantasmas: sin el Farol no sostienen al jugador aunque se pare "sobre" ellos.
      Sim sim(scene);
      sim.reset();
      sim.grant_ability(no_reveal);
      place(sim, 268.f, 672.f);  // sobre rb_farol_a (top y=680)
      for (int i = 0; i < 30; ++i) sim.step({});
      CHECK(sim.player().pos.y > 690.f);
    }
    // b) Con el Farol (solo el Farol) cada salto de la escalera es de uno simple: piso -> A -> B -> C -> repisa.
    struct Hop { float x0, y0; float dir; float gx0, gx1, gy; };
    const Hop hops[4] = {
        {296.f, 704.f, -1.f, 256.f, 280.f, 680.f},  // piso -> A (tx=32..34, top y=680), desde el este
        {276.f, 672.f, 1.f, 288.f, 312.f, 648.f},   // A -> B (tx=36..38, top y=648)
        {292.f, 640.f, -1.f, 256.f, 280.f, 616.f},  // B -> C (tx=32..34, top y=616)
        {272.f, 608.f, 1.f, 288.f, 312.f, 592.f},   // C -> repisa (tx=36..38, top y=592)
    };
    for (const auto& h : hops) {
      // Saltar en el lugar (subir al nivel del bloque) y recien despues avanzar hacia el: se parte de pie, quieto.
      const Attempt att{h.x0, h.y0, 0.f, h.dir, 2, 18, 999, 999, 8, 26, 90, false};
      const auto goal = [&](const Sim& s) {
        return s.player().grounded && s.player().pos.y < h.gy && s.player().pos.x > h.gx0 && s.player().pos.x < h.gx1;
      };
      const bool hop_ok = search_reach(scene, game::kAbilityReveal, att, goal);
      if (!hop_ok) std::fprintf(stderr, "salto fallido desde (%.0f,%.0f)\n", h.x0, h.y0);
      CHECK(hop_ok);
    }
    // c) Recorrido seguido: los bloques se revelan por cercania, el eco se lee arriba, y se guarda / limpia.
    Sim sim(scene);
    sim.reset();
    sim.grant_ability(game::kAbilityReveal);
    place(sim, 292.f, 700.f);
    for (int i = 0; i < 30; ++i) sim.step({});
    for (const char* n : steps) CHECK(find_name(scene, n)->active);
    place(sim, eco->x, eco->y);
    for (int i = 0; i < 20; ++i) sim.step({});
    CHECK(sim.player().grounded && sim.player().pos.y < 592.f);
    { Input act; act.interact = true; sim.step(act); }
    CHECK(eco->active && sim.take_dialog() >= 0 && game::compute_echoes(scene).found == 1);
    const auto bytes = game::encode_save(game::capture_save(sim));
    game::SaveData d;
    CHECK(game::decode_save(bytes.data(), bytes.size(), d) == game::SaveError::None);
    sim.reset();
    CHECK(!eco->active && !find_name(scene, "rb_farol_a")->active);
    CHECK(game::apply_save(sim, d) == game::SaveError::None);
    CHECK(eco->active && find_name(scene, "rb_farol_a")->active && find_name(scene, "rb_farol_c")->active);
    sim.reset();
    CHECK(!eco->active && !find_name(scene, "rb_farol_a")->active && game::compute_echoes(scene).found == 0);
  }

  std::puts("backtracking_test OK");
  return 0;
}
