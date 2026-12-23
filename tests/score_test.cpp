// Test sin GL: sistema de puntaje, récord persistente (highscore.ewhs), ingreso de nombre y acumulación en campaña.
#include "game/end_screen.hpp"
#include "game/hud.hpp"
#include "game/level_flow.hpp"
#include "game/score.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#define CHECK(c)                                                              \
  do {                                                                        \
    if (!(c)) {                                                               \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);       \
      return 1;                                                               \
    }                                                                         \
  } while (0)

using namespace ew;
using namespace ew::game;

namespace {

void set_env_var(const char* name, const std::string& val) {
#ifdef _WIN32
  _putenv_s(name, val.c_str());
#else
  setenv(name, val.c_str(), 1);
#endif
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "uso: score_test <slice.ewmap>\n");
    return 2;
  }
  const std::string slice_path = argv[1];

  // 1) Fórmula de puntaje determinista: recompensa huevos, enemigos, bosses, velocidad, sin muertes y desafío.
  {
    ScoreInput base;
    base.items = 2;
    base.items_total = 2;
    base.enemies_defeated = 4;
    base.bosses_defeated = 1;
    base.explored_pct = 100;
    base.elapsed_sec = 120.f;
    base.deaths = 0;
    base.hard_mode = false;
    base.level_completed = true;
    const uint32_t pts_s = compute_level_score(base);
    // 1000 (meta) + 1000 (2 huevos) + 500 (todos) + 600 (4 enemigos) + 1000 (1 boss) + 1000 (100% mapa)
    // + 960 (velocidad: (600-120)*2) + 800 (sin muertes) = 6860
    CHECK(pts_s == 6860u);

    ScoreInput with_deaths = base;
    with_deaths.deaths = 3;
    CHECK(compute_level_score(with_deaths) < pts_s);

    ScoreInput hard = base;
    hard.hard_mode = true;
    CHECK(compute_level_score(hard) == pts_s + pts_s / 2);

    // Piso en 0 aunque haya muchísimas muertes.
    ScoreInput floor_in;
    floor_in.deaths = 500;
    floor_in.level_completed = false;
    CHECK(compute_level_score(floor_in) == 0u);
  }

  // 2) Sanitización de nombres y formateo compacto <= kTxtCols para los 3 héroes.
  {
    CHECK(sanitize_player_name("  fede_99!  ") == "FEDE-99");
    CHECK(sanitize_player_name("abcdefghijklmnop") == "ABCDEFGHIJKL");
    CHECK(sanitize_player_name("   @@@   ").empty());

    for (int h = 0; h < kHeroCount; ++h) {
      HighScoreEntry e{987654u, HeroKind(h), "FEDERICO-999"};
      const std::string line = format_record_line(e);
      CHECK(line.size() <= std::size_t(kTxtCols));
      CHECK(line.find("RECORD:") == 0);
      CHECK(line.find("987654") != std::string::npos);
      for (char ch : line) CHECK(glyph_index(ch) != kGlyphNone);
    }
    CHECK(format_record_line(HighScoreEntry{}) == "RECORD: SIN MARCA AUN");
  }

  // 3) Codec binario highscore.ewhs: round-trip + rechazo de corrupción, CRC, magic, versión y campos inválidos.
  {
    const HighScoreEntry orig{12450u, HeroKind::Opossum, "FEDE"};
    const auto raw = encode_highscore(orig);
    HighScoreEntry dec;
    CHECK(decode_highscore(raw.data(), raw.size(), dec) == HighScoreError::None);
    CHECK(dec.score == orig.score && dec.hero == HeroKind::Opossum && dec.name == "FEDE");

    auto bad_crc = raw;
    bad_crc[10] ^= 0x55u;
    CHECK(decode_highscore(bad_crc.data(), bad_crc.size(), dec) == HighScoreError::BadCrc);

    auto bad_magic = raw;
    bad_magic[0] = 'X';
    CHECK(decode_highscore(bad_magic.data(), bad_magic.size(), dec) == HighScoreError::BadMagic);

    auto bad_ver = raw;
    bad_ver[4] = 99;
    CHECK(decode_highscore(bad_ver.data(), bad_ver.size(), dec) == HighScoreError::BadVersion);

    CHECK(decode_highscore(raw.data(), 8, dec) == HighScoreError::TooSmall);
    std::vector<uint8_t> huge(kHighScoreMaxBytes + 4, 0);
    CHECK(decode_highscore(huge.data(), huge.size(), dec) == HighScoreError::TooBig);
    CHECK(write_highscore_file("../highscore.ewhs", orig) == HighScoreError::BadField);
    CHECK(read_highscore_file("../highscore.ewhs", dec) == HighScoreError::BadField);
    CHECK(write_highscore_file("otro.txt", orig) == HighScoreError::BadField);
  }

  // 4) Ingreso de nombre en EndScreen (teclado + gamepad + Esc) y visibilidad en texto/HUD.
  {
    EndScreen es;
    EndStats st;
    st.title = "NIVEL 1: EL POZO";
    st.items = 1;
    st.items_total = 1;
    st.has_next = true;
    st.score = 4200u;
    st.hero = HeroKind::Beaver;
    st.is_new_record = true;
    es.open(st);
    CHECK(es.open() && es.entering_name());

    MenuInput in;
    in.key = 'F'; CHECK(es.handle(in) == EndAction::None);
    in.key = 'E'; CHECK(es.handle(in) == EndAction::None);
    in.key = 'D'; CHECK(es.handle(in) == EndAction::None);
    in.key = 'X'; CHECK(es.handle(in) == EndAction::None);
    in.key = EndScreen::kKeyBackspace; CHECK(es.handle(in) == EndAction::None);
    in.key = 'E'; CHECK(es.handle(in) == EndAction::None);
    CHECK(es.draft_name() == "FEDE");

    const auto txt_enter = end_screen_text(es);
    CHECK(txt_enter[1].find("NUEVO RECORD!") != std::string::npos);
    CHECK(txt_enter[7] == "> FEDE<");
    CHECK(txt_enter[8] == "HEROE: CASTOR");

    in = {};
    in.confirm = true;
    CHECK(es.handle(in) == EndAction::SaveRecord);
    CHECK(!es.entering_name() && es.open());
    CHECK(es.confirmed_name() == "FEDE");
    CHECK(es.cursor() == EndScreen::kNext);
    const auto txt_done = end_screen_text(es);
    CHECK(txt_done[3].find("PTS: 4200") != std::string::npos);
    CHECK(txt_done[10] == "RECORD: 4200 FEDE CASTOR");

    // Gamepad (up/right) + Esc fallback a VIAJERO cuando draft está vacío.
    es.open(st);
    CHECK(es.entering_name());
    in = {}; in.toggle = true;
    CHECK(es.handle(in) == EndAction::SaveRecord);
    CHECK(es.confirmed_name() == "VIAJERO");

    es.open(st);
    in = {}; in.up = true; es.handle(in);     // 'A'
    in = {}; in.up = true; es.handle(in);     // 'B'
    in = {}; in.right = true; es.handle(in);  // 'BA'
    CHECK(es.draft_name() == "BA");
  }

  // 5) Persistencia en disco y flujo completo con LevelFlow (récord guardado + recargado + acumulación en siguiente nivel).
  {
    const auto tmp_dir = std::filesystem::temp_directory_path() / "ew_score_test_dir";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    std::filesystem::create_directories(tmp_dir, ec);
    set_env_var("EW_SAVE_DIR", tmp_dir.string());

    LevelFlow flow;
    LevelFlowConfig cfg;
    cfg.map_path = slice_path;
    std::string err;
    CHECK(flow.init(cfg, err));

    PauseMenu pm;
    EndScreen es;
    DialogueBox dlg;
    HudTracker ht;
    flow.init_save(false, false, false, 0, true, pm);
    CHECK(!flow.highscore_path().empty());
    CHECK(!flow.best_score().valid());

    // Completar slice (derrotar boss + tocar goal) y disparar récord.
    flow.sim().set_hero(HeroKind::Opossum);
    pm.set_hero(HeroKind::Opossum);
    auto place = [&](float x, float y) {
      auto& p = flow.sim().world().points()[flow.sim().player_index()];
      p.pos = p.prev = {x, y};
      flow.scene().follow(x, y);
    };
    for (int bi = 0; bi < flow.sim().boss_count(); ++bi) {
      while (!flow.sim().boss(bi).defeated) {
        const auto& b = flow.sim().boss(bi);
        if (b.hurt > 0.f) {
          place(b.x, b.y - 48.f);
          flow.sim().step({});
          continue;
        }
        auto& p = flow.sim().world().points()[flow.sim().player_index()];
        p.pos = {b.x, b.y - Sim::kBossH - Sim::kPlayerRadius + 1.5f};
        p.prev = {p.pos.x, p.pos.y - 2.f};
        flow.scene().follow(p.pos.x, p.pos.y);
        flow.sim().step({});
      }
    }
    CHECK(flow.sim().bosses_defeated());
    CHECK(flow.sim().bosses_defeated_count() == flow.sim().boss_count());
    const Entity* goal = nullptr;
    for (const auto& e : flow.scene().entities()) {
      if (e.type == "goal") { goal = &e; break; }
    }
    CHECK(goal != nullptr);
    place(goal->x, goal->y);
    flow.sim().step({});
    CHECK(flow.sim().finished());

    const auto post = flow.post_step(pm, es, dlg, false);
    CHECK(post.opened_end && es.open());
    CHECK(es.entering_name());
    CHECK(es.stats().score > 0);
    const uint32_t first_score = es.stats().score;

    MenuInput in;
    for (char ch : std::string("ANA")) { in = {}; in.key = ch; es.handle(in); }
    in = {}; in.confirm = true;
    CHECK(es.handle(in) == EndAction::SaveRecord);
    CHECK(flow.commit_high_score(es.confirmed_name(), flow.sim().hero(), es.stats().score));
    CHECK(flow.best_score().valid());
    CHECK(flow.best_score().name == "ANA");
    CHECK(flow.best_score().hero == HeroKind::Opossum);
    CHECK(flow.best_score().score == first_score);

    // Pausa muestra el récord en fila 10.
    const auto ptxt = pause_text(pm, "0.2.0", format_record_line(flow.best_score()));
    CHECK(ptxt[10].find("ANA") != std::string::npos);
    CHECK(ptxt[10].find("ZARIG") != std::string::npos);

    // Nueva sesión de LevelFlow recarga automáticamente el récord desde disco.
    LevelFlow flow2;
    CHECK(flow2.init(cfg, err));
    PauseMenu pm2;
    flow2.init_save(false, false, false, 0, true, pm2);
    CHECK(flow2.best_score().valid());
    CHECK(flow2.best_score().score == first_score);
    CHECK(flow2.best_score().name == "ANA");
    CHECK(flow2.best_score().hero == HeroKind::Opossum);

    // Avanzar al siguiente nivel acumula campaign_score_.
    if (!flow.resolve_next_map().empty()) {
      std::string nerr;
      CHECK(flow.next_level(pm, es, dlg, ht, nerr));
      CHECK(flow.campaign_score() == first_score);
    }

    std::filesystem::remove_all(tmp_dir, ec);
  }

  std::puts("score_test OK");
  return 0;
}
