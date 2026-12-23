#include "game/score.hpp"

#include "map/crc32.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace ew::game {
namespace {

void put_u8(std::vector<uint8_t>& b, uint8_t v) { b.push_back(v); }
void put_u16(std::vector<uint8_t>& b, uint16_t v) {
  b.push_back(uint8_t(v));
  b.push_back(uint8_t(v >> 8));
}
void put_u32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i)));
}

uint16_t read_u16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t read_u32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

uint32_t crc_of(const uint8_t* p, std::size_t n) {
  return ew::map::crc32(std::span<const std::byte>(reinterpret_cast<const std::byte*>(p), n));
}

bool valid_name_char(unsigned char c) {
  return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-';
}

bool safe_highscore_path(const std::string& path) {
  if (path.empty() || path.find("..") != std::string::npos) return false;
  const std::filesystem::path p(path);
  return p.filename() == kHighScoreFileName;
}

}  // namespace

const char* highscore_error_str(HighScoreError e) {
  switch (e) {
    case HighScoreError::None: return "ok";
    case HighScoreError::TooSmall: return "archivo demasiado chico";
    case HighScoreError::TooBig: return "archivo demasiado grande";
    case HighScoreError::BadMagic: return "no es un récord (magic)";
    case HighScoreError::BadVersion: return "versión no soportada";
    case HighScoreError::BadCrc: return "CRC inválido";
    case HighScoreError::BadField: return "campo fuera de rango";
    case HighScoreError::Io: return "error de E/S";
  }
  return "?";
}

uint32_t compute_level_score(const ScoreInput& in) {
  int64_t pts = 0;
  if (in.level_completed) pts += 1000;
  const int items = std::max(0, in.items);
  const int total = std::max(0, in.items_total);
  pts += int64_t(items) * 500;
  if (total > 0 && items >= total) pts += 500;
  pts += int64_t(std::max(0, in.enemies_defeated)) * 150;
  pts += int64_t(std::max(0, in.bosses_defeated)) * 1000;
  pts += int64_t(std::clamp(in.explored_pct, 0, 100)) * 10;
  if (in.level_completed) {
    const int secs = (std::isfinite(in.elapsed_sec) && in.elapsed_sec > 0.f) ? int(in.elapsed_sec) : 0;
    const int speed_rem = std::max(0, 600 - secs);
    pts += int64_t(speed_rem) * 2;
    if (in.deaths <= 0) pts += 800;
  }
  pts -= int64_t(std::max(0, in.deaths)) * 200;
  if (pts < 0) pts = 0;
  if (in.hard_mode) pts = pts + pts / 2;
  if (pts > 9999999) pts = 9999999;
  return uint32_t(pts);
}

std::string sanitize_player_name(std::string_view raw) {
  std::string out;
  out.reserve(std::min(raw.size(), kMaxPlayerName));
  bool prev_space = true;
  for (unsigned char ch : raw) {
    if (ch >= 'a' && ch <= 'z') ch = static_cast<unsigned char>(ch - 'a' + 'A');
    if (ch == '_') ch = '-';
    if (!valid_name_char(ch)) continue;
    if (ch == ' ') {
      if (prev_space) continue;
      prev_space = true;
    } else {
      prev_space = false;
    }
    if (out.size() >= kMaxPlayerName) break;
    out.push_back(char(ch));
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

std::string format_record_line(const HighScoreEntry& e) {
  if (!e.valid()) return "RECORD: SIN MARCA AUN";
  const std::string score_str = std::to_string(e.score);
  std::string name = sanitize_player_name(e.name);
  if (name.empty()) name = "VIAJERO";
  std::string hero = hero_short_label(e.hero);
  std::string line = "RECORD: " + score_str + " " + name + " " + hero;
  if (line.size() <= std::size_t(kTxtCols)) return line;
  if (hero == "ZARIGUEYA") {
    hero = "ZARIG";
    line = "RECORD: " + score_str + " " + name + " " + hero;
    if (line.size() <= std::size_t(kTxtCols)) return line;
  }
  const std::size_t fixed = std::string("RECORD: ").size() + score_str.size() + 2u + hero.size();
  if (fixed < std::size_t(kTxtCols)) {
    const std::size_t avail = std::size_t(kTxtCols) - fixed;
    if (name.size() > avail) name.resize(avail);
    while (!name.empty() && name.back() == ' ') name.pop_back();
    line = "RECORD: " + score_str + " " + name + " " + hero;
  }
  if (line.size() > std::size_t(kTxtCols)) line.resize(std::size_t(kTxtCols));
  return line;
}

std::vector<uint8_t> encode_highscore(const HighScoreEntry& e) {
  std::string name = sanitize_player_name(e.name);
  if (name.empty()) name = "VIAJERO";
  std::vector<uint8_t> out = {'E', 'W', 'H', 'S'};
  put_u16(out, kHighScoreVersion);
  put_u16(out, 0);
  put_u32(out, e.score);
  put_u8(out, uint8_t(sanitize_hero(uint8_t(e.hero))));
  put_u8(out, uint8_t(name.size()));
  out.insert(out.end(), name.begin(), name.end());
  put_u32(out, crc_of(out.data(), out.size()));
  return out;
}

HighScoreError decode_highscore(const uint8_t* data, std::size_t size, HighScoreEntry& out) {
  constexpr std::size_t kFixedHdr = 14;  // 4 magic + 2 ver + 2 rsv + 4 score + 1 hero + 1 name_len
  constexpr std::size_t kCrc = 4;
  if (!data || size < kFixedHdr + kCrc) return HighScoreError::TooSmall;
  if (size > kHighScoreMaxBytes) return HighScoreError::TooBig;
  if (std::memcmp(data, "EWHS", 4) != 0) return HighScoreError::BadMagic;
  const uint16_t ver = read_u16(data + 4);
  const uint16_t rsv = read_u16(data + 6);
  if (ver != kHighScoreVersion) return HighScoreError::BadVersion;
  if (rsv != 0) return HighScoreError::BadField;
  const uint32_t score = read_u32(data + 8);
  const uint8_t hero_raw = data[12];
  const uint8_t nlen = data[13];
  if (hero_raw >= uint8_t(kHeroCount)) return HighScoreError::BadField;
  if (nlen == 0 || nlen > kMaxPlayerName) return HighScoreError::BadField;
  if (size != kFixedHdr + std::size_t(nlen) + kCrc) return HighScoreError::BadField;
  const uint32_t want_crc = read_u32(data + size - kCrc);
  if (crc_of(data, size - kCrc) != want_crc) return HighScoreError::BadCrc;
  std::string name(reinterpret_cast<const char*>(data + kFixedHdr), nlen);
  for (unsigned char c : name) {
    if (!valid_name_char(c)) return HighScoreError::BadField;
  }
  const std::string clean = sanitize_player_name(name);
  if (clean.empty()) return HighScoreError::BadField;
  out.score = score;
  out.hero = HeroKind(hero_raw);
  out.name = clean;
  return HighScoreError::None;
}

HighScoreError write_highscore_file(const std::string& path, const HighScoreEntry& e) {
  if (!safe_highscore_path(path)) return HighScoreError::BadField;
  const auto bytes = encode_highscore(e);
  std::error_code ec;
  const std::filesystem::path p(path);
  if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
  const std::filesystem::path tmp = p.string() + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) return HighScoreError::Io;
    f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    f.flush();
    if (!f) {
      f.close();
      std::filesystem::remove(tmp, ec);
      return HighScoreError::Io;
    }
  }
  std::filesystem::rename(tmp, p, ec);
  if (ec) {
    // En Windows rename falla si el destino existe; reemplazamos seguro tras haber escrito .tmp completo.
    std::error_code ec2;
    std::filesystem::remove(p, ec2);
    ec.clear();
    std::filesystem::rename(tmp, p, ec);
    if (ec) {
      std::filesystem::remove(tmp, ec2);
      return HighScoreError::Io;
    }
  }
  return HighScoreError::None;
}

HighScoreError read_highscore_file(const std::string& path, HighScoreEntry& out) {
  if (!safe_highscore_path(path)) return HighScoreError::BadField;
  std::ifstream f(path, std::ios::binary);
  if (!f) return HighScoreError::Io;
  std::vector<uint8_t> buf(kHighScoreMaxBytes + 1, uint8_t{0});
  f.read(reinterpret_cast<char*>(buf.data()), std::streamsize(buf.size()));
  const std::size_t n = std::size_t(f.gcount());
  if (n > kHighScoreMaxBytes) return HighScoreError::TooBig;
  return decode_highscore(buf.data(), n, out);
}

}  // namespace ew::game
