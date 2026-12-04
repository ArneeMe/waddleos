#include "apps/beredskap/BeredskapActivity.h"
#include "apps/store/AppStore.h"
#include "core/activities/ActivityManager.h"

// Apper on the reader: the emergency handbook, then the script apps; the rest is on Hjem.
namespace apps {

const std::vector<Builtin>& builtins() {
  static const std::vector<Builtin> list = {{"Beredskap", "Nødnumre, førstehjelp og egenberedskap"}};
  return list;
}

void openBuiltin(const size_t index) {
  if (index == 0) {
    activityManager.replaceActivity(
        std::make_unique<BeredskapActivity>(activityManager.getRenderer(), activityManager.getMappedInput()));
  }
}

}  // namespace apps
