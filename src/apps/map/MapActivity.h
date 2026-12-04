#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "Gpx.h"
#include "MapTiles.h"
#include "core/activities/Activity.h"

// Kart: a map of where the others are, from the last positions they shared.
// The map pieces (MapTiles) are on the SD card once "Last ned" has fetched the
// area around a place by name ("Oslo") or around the centre; without them the dots still show on a blank map with
// a scale. A tap on the map moves the centre there; a tap on a dot opens that
// person. "Rute" picks a GPX route or an earlier trip to draw, with how far is
// left; the trip being recorded is drawn too. The button at the bottom turns
// off-grid mode (position sharing) on and off.
class MapActivity final : public Activity {
 public:
  MapActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return downloading; }

 private:
  struct Box {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
  };
  enum Control { ZOOM_OUT, ZOOM_IN, ME, ROUTE, DOWNLOAD, CONTROLS };

  double centerLat = 0, centerLon = 0;
  bool haveCenter = false;
  bool followMe = true;  // keep me in the middle as I move
  int zoom = 14;
  int mapTop = 0, mapBottom = 0, toggleY = 0;
  Box controls[CONTROLS];
  std::vector<std::pair<uint8_t, Box>> taps;  // tap a dot: that person
  uint32_t shownChanges = 0;
  unsigned long drawnAt = 0;

  // "Last ned": one tile per loop pass, so the screen and Back keep working.
  std::vector<gpx::Point> route;  // the active route (Rute), or empty
  std::string routeName;

  bool downloading = false;
  std::vector<maptiles::Tile> queue;
  size_t done = 0;
  int failures = 0;
  std::string note;  // the line about the last download

  void fitAll();
  void press(Control c);
  void startDownload();
  void downloadNext();
  void stopDownload(const std::string& why);
};

// One person from the map: how far, which way (an arrow), how old the position
// is, height, battery, coordinates, when last heard, and "Skriv til …".
class PersonActivity final : public Activity {
 public:
  PersonActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, uint8_t member);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  uint8_t member;
  int writeY = 0;
  uint32_t shownChanges = 0;
  unsigned long drawnAt = 0;
};
