// Fuzz target: decoder del save (bytes arbitrarios). Nunca debe leer fuera del buffer ni
// crashear. Invariantes si acepta el input:
//  - un save de la versión actual re-codifica a exactamente los mismos bytes (formato canónico);
//  - un save de cualquier versión (v1..v5) se re-codifica como vigente, se vuelve a decodificar
//    sin error y el resultado es un punto fijo (encode(decode(encode(d))) == encode(d)).
#include "game/save.hpp"
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  ew::game::SaveData d;
  if (ew::game::decode_save(data, size, d) != ew::game::SaveError::None) return 0;
  const auto again = ew::game::encode_save(d);
  if (data[4] == ew::game::kSaveVersion &&
      (again.size() != size || std::memcmp(again.data(), data, size) != 0))
    std::abort();
  ew::game::SaveData d2;
  if (ew::game::decode_save(again.data(), again.size(), d2) != ew::game::SaveError::None) std::abort();
  const auto twice = ew::game::encode_save(d2);
  if (twice != again) std::abort();
  return 0;
}
