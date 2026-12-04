#pragma once

#include <string>
#include <vector>

#include "core/activities/Activity.h"

// Kart → "Rute": the routes in /Ruter and the trips in /Turer. A tap makes one
// the active route on the map; "Ingen rute" takes it away.
class RoutesActivity final : public Activity {
 public:
  RoutesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  std::vector<std::string> files;
  std::string active;
  int top = 0;
  int page = 0;
  int perPage = 1;
  int focus = 0;  // 0 = "Ingen rute", 1.. = files

  void choose(int index);
};
