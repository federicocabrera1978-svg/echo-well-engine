#pragma once
// Sistema de puntaje por nivel/campaña y persistencia binaria del récord (sin GL).
// Layout de highscore.ewhs (little-endian):
//   "EWHS" u16 version(1) u16 reservado(0) u32 score u8 hero u8 name_len char name[name_len] | u32 CRC-32
#include "game/hero.hpp"
#include "game/menu_text.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ew::game {

inline constexpr const char* kHighScoreFileName = "highscore.ewhs";
inline constexpr uint16_t kHighScoreVersion = 1;
inline constexpr std::size_t kMaxPlayerName = 12;
inline constexpr std::size_t kHighScoreMaxBytes = 128;

enum class HighScoreError { None, TooSmall, TooBig, BadMagic, BadVersion, BadCrc, BadField, Io };
const char* highscore_error_str(HighScoreError e);

struct ScoreInput {
  int items = 0;
  int items_total = 0;
  int enemies_defeated = 0;
  int bosses_defeated = 0;
  int explored_pct = 0;
  float elapsed_sec = 0.f;
  int deaths = 0;
  bool hard_mode = false;
  bool level_completed = true;
};

struct HighScoreEntry {
  uint32_t score = 0;
  HeroKind hero = HeroKind::Lantern;
  std::string name;

  bool valid() const { return score > 0 && !name.empty(); }
};

// Calcula el puntaje determinista de un nivel o intento (siempre >= 0).
uint32_t compute_level_score(const ScoreInput& in);

// Normaliza un nombre de jugador para la fuente 5×5: mayúsculas [A-Z0-9 -], recortado y <= kMaxPlayerName.
std::string sanitize_player_name(std::string_view raw);

// Devuelve una línea compacta <= kTxtCols (32): "RECORD: <PTS> <NOMBRE> <HEROE>".
std::string format_record_line(const HighScoreEntry& e);

std::vector<uint8_t> encode_highscore(const HighScoreEntry& e);
HighScoreError decode_highscore(const uint8_t* data, std::size_t size, HighScoreEntry& out);

HighScoreError write_highscore_file(const std::string& path, const HighScoreEntry& e);
HighScoreError read_highscore_file(const std::string& path, HighScoreEntry& out);

}  // namespace ew::game
