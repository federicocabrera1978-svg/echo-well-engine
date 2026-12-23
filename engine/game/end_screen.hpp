#pragma once
// Pantalla de final de nivel (sin GL): estadísticas, puntaje, ingreso de nombre de récord,
// siguiente nivel, reinicio, pausa y salida.
// Se dibuja en el light pass con u_txt (menu_text.hpp) y estética pixel-art en light.frag.
#include "game/hero.hpp"
#include "game/menu.hpp"
#include "game/menu_text.hpp"
#include "game/score.hpp"
#include "game/sim.hpp"
#include "game/story.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ew::game {

enum class EndAction { None, NextLevel, RestartLevel, OpenMenu, Quit, SaveRecord };

struct EndStats {
  std::string title;
  int items = 0, items_total = 0, deaths = 0;
  uint32_t abilities = 0;
  bool has_next = false;
  std::string next_label;
  float elapsed_sec = 0.f;
  bool campaign_done = false;
  bool true_ending = false;
  int max_hp = 1;
  bool dash_upgraded = false;
  int explored_pct = 0;
  bool hard_mode = false;
  uint32_t score = 0;
  uint32_t best_score = 0;
  std::string best_name;
  HeroKind best_hero = HeroKind::Lantern;
  HeroKind hero = HeroKind::Lantern;
  bool is_new_record = false;
};

inline char end_rank(const EndStats& s) {
  const bool all_items = (s.items_total == 0) || (s.items >= s.items_total);
  if (all_items && s.deaths == 0) return 'S';
  if ((all_items && s.deaths <= 3) || s.deaths <= 1) return 'A';
  return 'B';
}

class EndScreen {
 public:
  static constexpr int kNext = 0, kRestart = 1, kMenu = 2, kQuit = 3, kItemCount = 4;
  static constexpr int kKeyBackspace = 259;

  bool open() const { return open_; }
  int cursor() const { return cursor_; }
  const EndStats& stats() const { return stats_; }
  bool entering_name() const { return open_ && entering_name_; }
  const std::string& draft_name() const { return draft_name_; }
  const std::string& confirmed_name() const { return confirmed_name_; }

  void open(const EndStats& stats) {
    open_ = true;
    stats_ = stats;
    cursor_ = stats_.has_next ? kNext : kRestart;
    entering_name_ = stats_.is_new_record && stats_.score > 0;
    draft_name_.clear();
    confirmed_name_.clear();
  }
  void close() {
    open_ = false;
    entering_name_ = false;
  }

  EndAction handle(const MenuInput& in) {
    if (!open_) return EndAction::None;
    if (entering_name_) return handle_name_entry(in);
    if (in.toggle) return EndAction::OpenMenu;
    if (in.up) cursor_ = (cursor_ + kItemCount - 1) % kItemCount;
    if (in.down) cursor_ = (cursor_ + 1) % kItemCount;
    if (!in.confirm) return EndAction::None;
    switch (cursor_) {
      case kNext:
        if (!stats_.has_next) return EndAction::None;
        open_ = false;
        return EndAction::NextLevel;
      case kRestart:
        open_ = false;
        return EndAction::RestartLevel;
      case kMenu:
        return EndAction::OpenMenu;
      case kQuit:
        return EndAction::Quit;
      default:
        return EndAction::None;
    }
  }

 private:
  static constexpr const char* kWheel = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789- ";
  static constexpr int kWheelLen = 38;

  EndAction commit_name(bool fallback_default) {
    std::string clean = sanitize_player_name(draft_name_);
    if (clean.empty() && fallback_default) clean = "VIAJERO";
    if (clean.empty()) clean = "VIAJERO";
    confirmed_name_ = clean;
    stats_.best_score = stats_.score;
    stats_.best_name = clean;
    stats_.best_hero = stats_.hero;
    stats_.is_new_record = false;
    entering_name_ = false;
    cursor_ = stats_.has_next ? kNext : kRestart;
    return EndAction::SaveRecord;
  }

  EndAction handle_name_entry(const MenuInput& in) {
    if (in.toggle) return commit_name(true);
    if (in.confirm) return commit_name(true);
    if (in.key == kKeyBackspace || in.left) {
      if (!draft_name_.empty()) draft_name_.pop_back();
      return EndAction::None;
    }
    if (in.key >= 'A' && in.key <= 'Z') {
      if (draft_name_.size() < kMaxPlayerName) draft_name_.push_back(char(in.key));
      return EndAction::None;
    }
    if (in.key >= '0' && in.key <= '9') {
      if (draft_name_.size() < kMaxPlayerName) draft_name_.push_back(char(in.key));
      return EndAction::None;
    }
    if (in.key == ' ' || in.key == '-') {
      if (draft_name_.size() < kMaxPlayerName && !(in.key == ' ' && draft_name_.empty()))
        draft_name_.push_back(char(in.key));
      return EndAction::None;
    }
    // Soporte gamepad / flechas: arriba/abajo ciclan el último carácter, derecha agrega letra.
    if (in.up || in.down) {
      if (draft_name_.empty()) {
        draft_name_.push_back(in.up ? 'A' : '9');
      } else {
        const char cur = draft_name_.back();
        int idx = 0;
        for (int i = 0; i < kWheelLen; ++i)
          if (kWheel[i] == cur) { idx = i; break; }
        idx = (idx + (in.up ? 1 : kWheelLen - 1)) % kWheelLen;
        draft_name_.back() = kWheel[idx];
      }
      return EndAction::None;
    }
    if (in.right) {
      if (draft_name_.size() < kMaxPlayerName) draft_name_.push_back('A');
      return EndAction::None;
    }
    return EndAction::None;
  }

  bool open_ = false;
  bool entering_name_ = false;
  int cursor_ = kRestart;
  EndStats stats_{};
  std::string draft_name_;
  std::string confirmed_name_;
};

inline std::array<std::string, kTxtRows> end_screen_text(const EndScreen& e) {
  std::array<std::string, kTxtRows> t{};
  const auto& s = e.stats();
  t[0] = s.true_ending ? std::string(kEndTitleTrue) : (s.campaign_done ? std::string(kEndTitleVictory) : std::string("NIVEL COMPLETADO"));
  t[1] = e.entering_name()
             ? ("NUEVO RECORD! " + std::to_string(s.score) + " PTS")
             : (s.true_ending ? std::string(kEndSubtitleTrue) : (s.title.empty() ? "CAMINO SUPERADO" : s.title));
  const std::string egg_str =
      s.items_total > 0 ? std::to_string(s.items) + "/" + std::to_string(s.items_total) : std::string("-");
  t[2] = (s.explored_pct > 0)
             ? ("HUEVOS: " + egg_str + "   MAPA: " + std::to_string(s.explored_pct))
             : ("HUEVOS:  " + egg_str);
  if (s.score > 0) {
    if (s.hard_mode) {
      t[3] = "MUERTES:" + std::to_string(s.deaths) + " PTS:" + std::to_string(s.score) + " DESAFIO";
    } else {
      t[3] = "MUERTES: " + std::to_string(s.deaths) + "  PTS: " + std::to_string(s.score);
    }
  } else {
    t[3] = "MUERTES: " + std::to_string(s.deaths) + (s.hard_mode ? "   DESAFIO" : "");
  }
  auto build_abs = [&](bool compact) {
    const std::string sep = compact ? "/" : " + ";
    std::string out;
    auto add = [&](std::string_view tag) {
      if (!out.empty()) out += sep;
      out += tag;
    };
    if (s.abilities & kAbilityDoubleJump) add(compact ? "DJ" : "DOBLE SALTO");
    if ((s.abilities & kAbilityDash) || s.dash_upgraded) add(s.dash_upgraded ? "DASH II" : "DASH");
    if (s.abilities & kAbilityWallClimb) add(compact ? "ESC" : "ESCALADA");
    if (s.abilities & kAbilityReveal) add("FAROL");
    if (s.max_hp > 1) add("+" + std::to_string(s.max_hp - 1) + "HP");
    return out;
  };
  const std::string abs_full = build_abs(false);
  if (abs_full.empty()) {
    t[4] = "HABILIDADES: NINGUNA";
  } else if (std::string("HABILIDADES: " + abs_full).size() <= std::size_t(kTxtCols)) {
    t[4] = "HABILIDADES: " + abs_full;
  } else {
    t[4] = "HAB: " + build_abs(true);
  }
  if (s.elapsed_sec > 0.f || s.campaign_done) {
    const int secs = s.elapsed_sec > 0.f ? int(s.elapsed_sec) : 0;
    const int mm = secs / 60 > 99 ? 99 : secs / 60;
    const int ss = secs % 60;
    const std::string tm = std::to_string(mm) + ":" + (ss < 10 ? "0" : "") + std::to_string(ss);
    t[5] = "TIEMPO:  " + tm + "   RANGO: " + std::string(1, end_rank(s));
  }
  if (e.entering_name()) {
    t[6] = "INGRESA TU NOMBRE:";
    t[7] = "> " + e.draft_name() + (e.draft_name().size() < kMaxPlayerName ? "<" : "");
    t[8] = "HEROE: " + std::string(hero_short_label(s.hero));
    t[9] = "A-Z 0-9  BORRAR  ENTER OK";
    if (s.best_score > 0 && !s.best_name.empty()) {
      t[10] = format_record_line(HighScoreEntry{s.best_score, s.best_hero, s.best_name});
    } else {
      t[10] = "PRIMER RECORD DEL POZO";
    }
    t[11] = "ENTER GUARDA   ESC VIAJERO";
  } else {
    auto row = [&](int idx, const std::string& label) {
      return std::string(e.cursor() == idx ? "> " : "  ") + label;
    };
    const std::string next_lbl = s.has_next
                                     ? (s.next_label.empty() ? std::string("SIGUIENTE NIVEL") : s.next_label)
                                     : std::string("FIN DE LA AVENTURA");
    t[6] = row(EndScreen::kNext, next_lbl);
    t[7] = row(EndScreen::kRestart, "REINICIAR NIVEL");
    t[8] = row(EndScreen::kMenu, "MENU DE PAUSA");
    t[9] = row(EndScreen::kQuit, "SALIR");
    if (s.best_score > 0 && !s.best_name.empty()) {
      t[10] = format_record_line(HighScoreEntry{s.best_score, s.best_hero, s.best_name});
    } else if (s.score > 0) {
      t[10] = "RECORD: SIN MARCA AUN";
    }
    t[11] = "ENTER CONFIRMA   R CHECKPOINT";
  }
  for (auto& line : t)
    if (line.size() > std::size_t(kTxtCols)) line.resize(std::size_t(kTxtCols));
  return t;
}

}  // namespace ew::game
