#include "apps/beredskap/BeredskapActivity.h"
#include "apps/store/AppStore.h"
#include "apps/wiki/WikiActivity.h"
#include "core/activities/ActivityManager.h"

// Apper on the reader: the emergency handbook and Wikipedia, then the script apps; the rest is on Hjem.
namespace apps {

const std::vector<Builtin>& builtins() {
  static const std::vector<Builtin> list = {{"Beredskap", "Nødnumre, førstehjelp og egenberedskap"},
                                            {"Wikipedia", "Fra minnekortet, uten nett"}};
  return list;
}

void openBuiltin(const size_t index) {
  auto& renderer = activityManager.getRenderer();
  auto& input = activityManager.getMappedInput();
  if (index == 0) {
    activityManager.replaceActivity(std::make_unique<BeredskapActivity>(renderer, input));
  } else if (index == 1) {
    activityManager.replaceActivity(std::make_unique<WikiActivity>(renderer, input));
  }
}

}  // namespace apps
