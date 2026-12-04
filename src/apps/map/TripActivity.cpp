#include "TripActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>

#include <algorithm>
#include <cstdio>
#include <ctime>

#include "MapActivity.h"
#include "apps/messages/MeshUi.h"
#include "core/MappedInputManager.h"
#include "core/WaddleSettings.h"
#include "core/fontIds.h"
#include "services/mesh/MeshGps.h"
#include "services/mesh/MeshNode.h"
#include "services/mesh/MeshSettings.h"

namespace {
constexpr int SIDE = 20;
constexpr size_t MAX_EARLIER = 12;

std::string duration(const uint32_t seconds) {
  char text[24];
  if (seconds >= 3600) {
    snprintf(text, sizeof(text), "%u t %02u min", unsigned(seconds / 3600), unsigned(seconds / 60 % 60));
  } else {
    snprintf(text, sizeof(text), "%u min", unsigned(seconds / 60));
  }
  return text;
}

std::string speed(const double metres, const uint32_t seconds) {
  if (seconds < 60) return "–";
  char text[24];
  snprintf(text, sizeof(text), "%.1f km/t", metres / seconds * 3.6);
  std::string out = text;
  std::replace(out.begin(), out.end(), '.', ',');
  return out;
}

// "/Turer/2026-10-27 14-20.gpx" -> "27.10.2026 14:20".
std::string when(const std::string& path) {
  const std::string name = path.substr(path.rfind('/') + 1);
  if (name.size() < 16) return name;
  return name.substr(8, 2) + "." + name.substr(5, 2) + "." + name.substr(0, 4) + " " + name.substr(11, 2) + ":" +
         name.substr(14, 2);
}
}  // namespace

TripActivity::TripActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Trip", renderer, mappedInput) {}

void TripActivity::onEnter() {
  Activity::onEnter();
  earlier.clear();
  for (const auto& path : gpx::files()) {
    if (path.compare(0, 7, "/Turer/") != 0 || path == gpx::tripFile()) continue;  // not the one going on
    Earlier e{path, {}};
    std::vector<gpx::Point> points;
    if (gpx::read(path, points, &e.summary)) earlier.push_back(e);
    if (earlier.size() >= MAX_EARLIER) break;
  }
  requestUpdate();
}

void TripActivity::toggle() {
  MESH_SETTINGS.onTrip = MESH_SETTINGS.onTrip ? 0 : 1;
  SETTINGS.saveToFile();
  mesh::Node::get().startCheck();
  if (!MESH_SETTINGS.onTrip) {
    onEnter();  // the trip just ended is in the list now
  } else {
    requestUpdate();
  }
}

void TripActivity::showOnMap(const std::string& path) {
  gpx::setActiveRoute(path);
  activityManager.replaceActivity(std::make_unique<MapActivity>(renderer, mappedInput));
}

void TripActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back) || mappedInput.wasHomeGesture()) {
    activityManager.goHome();
    return;
  }
  const int count = 2 + static_cast<int>(earlier.size());
  if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::PageForward)) {
    focus = (focus + 1) % count;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::PageBack)) {
    focus = (focus + count - 1) % count;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Confirm)) {
    if (focus == 0) {
      toggle();
    } else if (focus == 1) {
      activityManager.replaceActivity(std::make_unique<MapActivity>(renderer, mappedInput));
    } else {
      showOnMap(earlier[focus - 2].path);
    }
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (y >= buttonY && y < buttonY + 72) {
      if (x < renderer.getScreenWidth() / 2) {
        toggle();
      } else {
        activityManager.replaceActivity(std::make_unique<MapActivity>(renderer, mappedInput));
      }
      return;
    }
    if (y >= listY) {
      const size_t i = (y - listY) / rowH;
      if (i < earlier.size()) showOnMap(earlier[i].path);
      return;
    }
  }
  // The numbers change as the trip goes on.
  if (MESH_SETTINGS.onTrip && millis() - drawnAt > 30000) requestUpdate();
}

void TripActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  drawnAt = millis();
  renderer.clearScreen();
  int y = meshui::drawTitle(renderer, "Tur");
  const bool on = MESH_SETTINGS.onTrip;
  gpx::Summary now;
  const bool recording = gpx::tripNow(now);

  if (on) {
    // The trip so far, big.
    const uint32_t seconds = recording && now.last > now.first ? now.last - now.first : 0;
    const std::string far = meshui::distanceText(recording ? now.metres : 0);
    renderer.drawText(UI_12_FONT_ID, SIDE, y + 4, "Turen så langt", true, EpdFontFamily::BOLD);
    y += 44;
    const int col = (width - 2 * SIDE) / 2;
    const auto cell = [&](const int x, const int cy, const char* label, const std::string& value) {
      renderer.drawText(SMALL_FONT_ID, x, cy, label);
      renderer.drawText(UI_12_FONT_ID, x, cy + 24, value.c_str(), true, EpdFontFamily::BOLD);
    };
    cell(SIDE, y, "Gått", far);
    cell(SIDE + col, y, "Tid", duration(seconds));
    y += 76;
    cell(SIDE, y, "Snittfart", speed(now.metres, seconds));
    cell(SIDE + col, y, "Stigning", std::to_string(now.climb) + " m");
    y += 76;
    const auto& fix = mesh::gps::lastFix();
    const std::string gps = fix.valid ? "Høyde " + std::to_string(fix.altitude) + " moh · " +
                                            std::to_string(fix.satellites) + " satellitter"
                                      : std::string("Venter på GPS (ute, fri sikt mot himmelen)");
    renderer.drawText(SMALL_FONT_ID, SIDE, y, gps.c_str());
    y += 40;
  } else {
    const auto lines = renderer.wrappedText(
        SMALL_FONT_ID, "Start en tur: GPS-en slås på, de andre ser hvor du er, og sporet lagres på kortet.",
        width - 2 * SIDE, 3);
    for (const auto& line : lines) {
      renderer.drawText(SMALL_FONT_ID, SIDE, y + 4, line.c_str());
      y += renderer.getLineHeight(SMALL_FONT_ID);
    }
    y += 20;
  }

  // Start/Stopp and Vis på kart.
  buttonY = y;
  const int bw = (width - 2 * SIDE - 14) / 2;
  const char* labels[] = {on ? "Stopp tur" : "Start tur", "Vis på kart"};
  for (int b = 0; b < 2; b++) {
    const int x = SIDE + b * (bw + 14);
    const bool dark = b == 0 ? (on || focus == 0) : focus == 1;
    if (dark) {
      renderer.fillRoundedRect(x, y, bw, 64, 14, Color::Black);
    } else {
      renderer.drawRoundedRect(x, y, bw, 64, 2, 14, true);
    }
    if (b == 0 && on && focus == 0) renderer.drawRoundedRect(x + 6, y + 6, bw - 12, 52, 2, 10, false);
    const int tw = renderer.getTextWidth(UI_12_FONT_ID, labels[b], EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, x + (bw - tw) / 2, y + 18, labels[b], !dark, EpdFontFamily::BOLD);
  }
  y += 92;

  // Earlier trips.
  renderer.drawText(SMALL_FONT_ID, SIDE, y, "TIDLIGERE TURER");
  y += 30;
  listY = y;
  if (earlier.empty()) {
    renderer.drawText(SMALL_FONT_ID, SIDE, y + 10, "Ingen ennå. Turene lagres i /Turer.");
  }
  for (size_t i = 0; i < earlier.size() && y + rowH <= height - 10; i++) {
    const auto& e = earlier[i];
    if (focus == int(i) + 2) renderer.fillRect(0, y + 1, 6, rowH - 2);
    renderer.drawText(UI_12_FONT_ID, SIDE, y + 8, when(e.path).c_str(), true, EpdFontFamily::BOLD);
    std::string line = meshui::distanceText(e.summary.metres);
    if (e.summary.last > e.summary.first) line += " · " + duration(e.summary.last - e.summary.first);
    if (e.summary.climb) line += " · " + std::to_string(e.summary.climb) + " m opp";
    renderer.drawText(SMALL_FONT_ID, SIDE, y + 42, line.c_str());
    y += rowH;
    renderer.drawLine(SIDE, y, width - SIDE, y);
  }
  renderer.displayBuffer();
}
