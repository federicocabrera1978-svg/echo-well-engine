#pragma once
// Progresión de niveles de campaña y resolución segura de mapas .ewmap (sin GL).
#include "core/paths.hpp"
#include "game/story.hpp"

#include <array>
#include <string>
#include <string_view>

namespace ew::game {

struct LevelInfo {
  std::string_view map_name;
  std::string_view title;
  std::string_view next_map;
  uint8_t presence = 0;  // 0 = inframundo (Acto I), 1..3 = presencia evolutiva (Acto II)
};

inline constexpr std::array<LevelInfo, 13> kCampaignLevels{{
    {"world", kWorldTitle, "ep1", 0},
    {"slice", "NIVEL 1: EL POZO", "level2", 0},
    {"level2", "NIVEL 2: LAS CATACUMBAS", "level3", 0},
    {"level3", "NIVEL 3: LA GUARIDA DEL WYRM", "ep1", 0},
    {"ep1", "EP 1: LA BOCA DEL POZO", "ep2", 1},
    {"ep2", "EP 2: BOSQUE DE ESCARCHA", "ep3", 1},
    {"ep3", "EP 3: ACUEDUCTOS HELADOS", "ep4", 2},
    {"ep4", "EP 4: LA FORJA APAGADA", "ep5", 2},
    {"ep5", "EP 5: VIADUCTO DE LOS ECOS", "ep6", 2},
    {"ep6", "EP 6: CLAUSTROS DE LA ORDEN", "ep7", 3},
    {"ep7", "EP 7: AGUJA DEL INVIERNO", "ep8", 3},
    {"ep8", "EP 8: RELICARIO DEL SOL", "act3", 3},
    {"act3", "ACTO III: LA SUPERFICIE", "", 3},
}};

// Valida nombre lógico de mapa (evita traversal o separadores cuando viene de save.ewsv).
inline bool valid_map_name(std::string_view name) {
  if (name.empty() || name.size() > 64) return false;
  for (unsigned char c : name) {
    const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    if (!ok) return false;
  }
  return true;
}

inline const LevelInfo* find_campaign_level(std::string_view map_name) {
  for (const auto& lvl : kCampaignLevels)
    if (lvl.map_name == map_name) return &lvl;
  return nullptr;
}

inline std::string_view next_campaign_map(std::string_view map_name) {
  const auto* lvl = find_campaign_level(map_name);
  return lvl ? lvl->next_map : std::string_view{};
}

// True en mapas que cierran un acto completo (Acto I: world/level3; Acto II: ep8; Acto III: act3).
inline bool is_act_finale(std::string_view map_name) {
  return map_name == "world" || map_name == "level3" || map_name == "ep8" || map_name == "act3";
}

// Etiqueta de la opción kNext en EndScreen (<= kTxtCols).
inline std::string next_level_label(std::string_view /*map_name*/, std::string_view next_map) {
  if (next_map == "ep1") return "INICIAR ACTO II";
  if (next_map == "act3") return "INICIAR ACTO III";
  if (!next_map.empty()) return "SIGUIENTE NIVEL";
  return {};
}

// Nivel de presencia visual evolutiva (0 en Acto I, 1..3 en Acto II ep1..ep8).
inline int campaign_presence_level(std::string_view map_name) {
  const auto* lvl = find_campaign_level(map_name);
  return lvl ? int(lvl->presence) : 0;
}

inline float hero_presence_scale(int level) {
  if (level <= 0) return 1.0f;
  if (level == 1) return 1.15f;
  if (level == 2) return 1.25f;
  return 1.38f;
}

inline float hero_presence_lantern_mult(int level) {
  if (level <= 0) return 1.0f;
  if (level == 1) return 1.12f;
  if (level == 2) return 1.25f;
  return 1.40f;
}

// Título legible para la fuente 5×5 del HUD/pantalla de final.
inline std::string level_title(std::string_view map_name) {
  if (const auto* lvl = find_campaign_level(map_name)) return std::string(lvl->title);
  std::string out;
  out.reserve(map_name.size());
  for (unsigned char c : map_name) {
    if (c >= 'a' && c <= 'z') out.push_back(char(c - 'a' + 'A'));
    else if (c == '_') out.push_back(' ');
    else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == ' ') out.push_back(char(c));
  }
  return out.empty() ? std::string("NIVEL") : out;
}

// Busca `<map_name>.ewmap` junto al mapa actual, junto al ejecutable, en cwd o en `build_maps_dir`.
inline std::string resolve_map_file(std::string_view map_name, const std::string& current_map_path,
                                    const std::string& exe_root, const std::string& build_maps_dir = {}) {
  if (!valid_map_name(map_name)) return {};
  const std::string fname = std::string(map_name) + ".ewmap";
  if (!current_map_path.empty()) {
    const std::string cand = ew::core::join(ew::core::parent_path(current_map_path), fname);
    if (ew::core::file_exists(cand)) return cand;
  }
  if (!exe_root.empty()) {
    const std::string cand = ew::core::join(exe_root, "assets/maps/bin/" + fname);
    if (ew::core::file_exists(cand)) return cand;
  }
  {
    const std::string cand = "assets/maps/bin/" + fname;
    if (ew::core::file_exists(cand)) return cand;
  }
  if (!build_maps_dir.empty()) {
    const std::string cand = ew::core::join(build_maps_dir, fname);
    if (ew::core::file_exists(cand)) return cand;
  }
  return {};
}

}  // namespace ew::game
