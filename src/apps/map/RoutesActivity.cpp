#include "RoutesActivity.h"

#include <GfxRenderer.h>

#include <algorithm>

#include "Gpx.h"
#include "MapActivity.h"
#include "apps/messages/MeshUi.h"
#include "core/MappedInputManager.h"
#include "core/fontIds.h"

namespace {
constexpr int SIDE = 20;
constexpr int ROW_H = 76;

// "/Turer/2026-10-27 14-20.gpx" -> "Tur 27.10.2026 14:20"; "/Ruter/Kikut.gpx" -> "Kikut".
std::string label(const std::string& path, bool& isTrip) {
  const std::string name = path.substr(path.rfind('/') + 1, path.size() - path.rfind('/') - 5);
  isTrip = path.compare(0, 7, "/Turer/") == 0;
  if (isTrip && name.size() >= 16) {
    return "Tur " + name.substr(8, 2) + "." + name.substr(5, 2) + "." + name.substr(0, 4) + " " + name.substr(11, 2) +
           ":" + name.substr(14, 2);
  }
  return name;
}
}  // namespace

RoutesActivity::RoutesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Routes", renderer, mappedInput) {}

void RoutesActivity::onEnter() {
  Activity::onEnter();
  files = gpx::files();
  active = gpx::activeRoute();
  requestUpdate();
}

void RoutesActivity::choose(const int index) {
  gpx::setActiveRoute(index <= 0 ? "" : files[index - 1]);
  activityManager.replaceActivity(std::make_unique<MapActivity>(renderer, mappedInput));
}

void RoutesActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back) || mappedInput.wasHomeGesture()) {
    activityManager.replaceActivity(std::make_unique<MapActivity>(renderer, mappedInput));
    return;
  }
  const int count = static_cast<int>(files.size()) + 1;
  if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::PageForward)) {
    focus = (focus + 1) % count;
    page = focus / perPage;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::PageBack)) {
    focus = (focus + count - 1) % count;
    page = focus / perPage;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Confirm)) {
    choose(focus);
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y) && y >= top) {
    const int bottom = renderer.getScreenHeight() - 70;
    if (y >= bottom) {
      const int pages = (count + perPage - 1) / perPage;
      page = std::max(0, std::min(pages - 1, page + (x < renderer.getScreenWidth() / 2 ? -1 : 1)));
      requestUpdate();
      return;
    }
    const int index = page * perPage + (y - top) / ROW_H;
    if (index < count) choose(index);
  }
}

void RoutesActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  renderer.clearScreen();
  top = meshui::drawTitle(renderer, "Rute");
  const int count = static_cast<int>(files.size()) + 1;
  perPage = std::max(1, (height - 70 - top) / ROW_H);
  int y = top;
  for (int i = page * perPage; i < count && i < (page + 1) * perPage; i++) {
    if (i == focus) renderer.fillRect(0, y + 1, 6, ROW_H - 2);
    bool isTrip = false;
    const std::string name = i == 0 ? "Ingen rute" : label(files[i - 1], isTrip);
    const bool on = i == 0 ? active.empty() : files[i - 1] == active;
    renderer.drawText(UI_12_FONT_ID, SIDE, y + 10,
                      renderer.truncatedText(UI_12_FONT_ID, name.c_str(), width - 2 * SIDE - 60, EpdFontFamily::BOLD)
                          .c_str(),
                      true, EpdFontFamily::BOLD);
    const char* note = i == 0 ? "Ingen linje på kartet" : isTrip ? "Din tur" : "Rute fra /Ruter";
    renderer.drawText(SMALL_FONT_ID, SIDE, y + 44, note);
    if (on) {
      const int w = renderer.getTextWidth(SMALL_FONT_ID, "valgt", EpdFontFamily::BOLD);
      renderer.drawText(SMALL_FONT_ID, width - SIDE - w, y + 28, "valgt", true, EpdFontFamily::BOLD);
    }
    y += ROW_H;
    renderer.drawLine(SIDE, y, width - SIDE, y);
  }
  if (files.empty()) {
    const auto lines = renderer.wrappedText(
        SMALL_FONT_ID, "Legg GPX-filer i /Ruter med «waddle add -d /Ruter tur.gpx». Turene dine kommer her av seg selv.",
        width - 2 * SIDE, 4);
    for (const auto& line : lines) {
      y += renderer.getLineHeight(SMALL_FONT_ID);
      renderer.drawText(SMALL_FONT_ID, SIDE, y, line.c_str());
    }
  }
  const int pages = (count + perPage - 1) / perPage;
  if (pages > 1) {
    const std::string footer = "Side " + std::to_string(page + 1) + " av " + std::to_string(pages);
    renderer.drawCenteredText(SMALL_FONT_ID, height - 46, footer.c_str());
    if (page > 0) renderer.drawText(UI_12_FONT_ID, SIDE, height - 50, "<", true, EpdFontFamily::BOLD);
    if (page + 1 < pages) renderer.drawText(UI_12_FONT_ID, width - SIDE - 20, height - 50, ">", true, EpdFontFamily::BOLD);
  }
  renderer.displayBuffer();
}
