// Test sin GL: el corpus semilla de fuzz_save (tests/fuzz/corpus/save) tiene que seguir siendo
// válido y cubrir todas las versiones del formato (v1..v5). Si sube kSaveVersion, hay que
// regenerarlo con tools/gen_save_corpus.py y este test avisa.
#include "game/save.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <vector>

int main(int argc, char** argv) {
  if (argc < 2) { std::fprintf(stderr, "uso: save_corpus_test <dir_corpus_save>\n"); return 2; }
  std::set<int> versions;
  int valid = 0;
  for (const auto& e : std::filesystem::directory_iterator(argv[1])) {
    std::ifstream f(e.path(), std::ios::binary);
    std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    ew::game::SaveData d;
    const auto err = ew::game::decode_save(b.data(), b.size(), d);
    if (err != ew::game::SaveError::None) {
      std::fprintf(stderr, "FAIL: %s no decodifica (%s)\n", e.path().filename().string().c_str(), ew::game::save_error_str(err));
      return 1;
    }
    ++valid;
    versions.insert(b[4]);
  }
  for (int v = 1; v <= ew::game::kSaveVersion; ++v)
    if (!versions.count(v)) { std::fprintf(stderr, "FAIL: el corpus no tiene un save v%d\n", v); return 1; }
  std::printf("save_corpus_test OK: %d saves válidos, v1..v%d cubiertos\n", valid, int(ew::game::kSaveVersion));
  return 0;
}
