#pragma once

#include <string>
#include <vector>

#include "Gpx.h"
#include "core/activities/Activity.h"

// Tur: start and stop a trip ("På tur": GPS on, position shared, the track
// saved to /Turer), the trip so far in numbers, and earlier trips. A tap on an
// earlier trip shows it on Kart.
class TripActivity final : public Activity {
 public:
  TripActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct Earlier {
    std::string path;
    gpx::Summary summary;
  };
  std::vector<Earlier> earlier;  // newest first
  int buttonY = 0, mapY = 0, listY = 0;
  int rowH = 76;
  int focus = 0;  // 0 = Start/Stopp, 1 = Vis på kart, 2.. = earlier trips
  unsigned long drawnAt = 0;

  void toggle();
  void showOnMap(const std::string& path);
};
