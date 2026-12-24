// Test sin GL (Acto II, Etapa 0): valida la cadena ep1..ep8 en campaign.hpp,
// títulos en fuente 5x5, niveles de presencia evolutiva (0..3) y FrameData en slice.
#include "game/campaign.hpp"
#include "game/frame_view.hpp"
#include "game/menu_text.hpp"
#include "game/scene.hpp"
#include "game/sim.hpp"
#include "game/story.hpp"

#include <cmath>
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

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "uso: act2_base_test <slice.ewmap>\n");
    return 2;
  }

  // 1. Cadena completa ep1 -> ep2 -> ... -> ep8 -> "" y títulos válidos.
  const char* eps[] = {"ep1", "ep2", "ep3", "ep4", "ep5", "ep6", "ep7", "ep8"};
  for (std::size_t i = 0; i < 8; ++i) {
    const auto* info = game::find_campaign_level(eps[i]);
    CHECK(info != nullptr);
    CHECK(info->title.size() <= std::size_t(game::kTxtCols));
    CHECK(game::story_speaker_valid(info->title));
    if (i + 1 < 8) {
      CHECK(game::next_campaign_map(eps[i]) == eps[i + 1]);
    } else {
      CHECK(game::next_campaign_map(eps[i]) == "act3");
    }
  }

  // 2. Niveles de presencia: 0 para Acto I y desconocido, 1..3 para ep1..ep8.
  CHECK(game::campaign_presence_level("world") == 0);
  CHECK(game::campaign_presence_level("slice") == 0);
  CHECK(game::campaign_presence_level("level2") == 0);
  CHECK(game::campaign_presence_level("level3") == 0);
  CHECK(game::campaign_presence_level("desconocido") == 0);
  CHECK(game::campaign_presence_level("ep1") == 1);
  CHECK(game::campaign_presence_level("ep2") == 1);
  CHECK(game::campaign_presence_level("ep3") == 2);
  CHECK(game::campaign_presence_level("ep4") == 2);
  CHECK(game::campaign_presence_level("ep5") == 2);
  CHECK(game::campaign_presence_level("ep6") == 3);
  CHECK(game::campaign_presence_level("ep7") == 3);
  CHECK(game::campaign_presence_level("ep8") == 3);

  // 3. Escala de héroe y farol estrictamente crecientes de nivel 0 a 3.
  for (int lvl = 0; lvl < 3; ++lvl) {
    CHECK(game::hero_presence_scale(lvl) < game::hero_presence_scale(lvl + 1));
    CHECK(game::hero_presence_lantern_mult(lvl) < game::hero_presence_lantern_mult(lvl + 1));
  }
  CHECK(std::fabs(game::hero_presence_scale(0) - 1.0f) < 1e-4f);
  CHECK(std::fabs(game::hero_presence_lantern_mult(0) - 1.0f) < 1e-4f);

  // 4. En mapas del Acto I (slice), FrameData mantiene hero_presence = 0 y escala 1.0.
  game::Scene scene;
  std::string err;
  CHECK(scene.load(argv[1], err));
  game::Sim sim(scene);
  game::FrameData fv;
  game::build_world_frame(fv, scene, sim, 0.f, false, false);
  CHECK(fv.hero_presence == 0);
  CHECK(std::fabs(fv.player_squash_x - 1.0f) < 1e-4f);
  CHECK(std::fabs(fv.player_squash_y - 1.0f) < 1e-4f);

  std::printf("act2_base OK (ep1..ep8, presence 0..3)\n");
  return 0;
}
