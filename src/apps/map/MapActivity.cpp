#include "MapActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <cmath>
#include <vector>

#include "RoutesActivity.h"
#include "apps/messages/MeshUi.h"
#include "apps/messages/MessagesActivity.h"
#include "apps/store/AppNet.h"
#include "core/WaddleSettings.h"
#include "core/MappedInputManager.h"
#include "core/activities/util/KeyboardEntryActivity.h"
#include "core/fontIds.h"
#include "services/mesh/MeshGps.h"
#include "services/mesh/MeshNode.h"
#include "services/mesh/MeshSettings.h"

namespace {

constexpr int SIDE = 20;

mesh::Node& node() { return mesh::Node::get(); }

// My position: the GPS now, or what I last shared.
bool myPosition(mesh::Position& mine) {
  const auto& fix = mesh::gps::lastFix();
  if (fix.valid) {
    mine.latE7 = fix.latE7;
    mine.lonE7 = fix.lonE7;
    mine.altitude = fix.altitude;
    mine.time = fix.time;
    return true;
  }
  const auto& self = node().member(node().network().me);
  if (!self.hasPosition) return false;
  mine = self.position;
  return true;
}

}  // namespace

MapActivity::MapActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Map", renderer, mappedInput) {}

namespace {

constexpr int CONTROL_H = 64;
constexpr int GAP = 10;

// Everyone's last position, and mine.
std::vector<mesh::Position> everyone() {
  std::vector<mesh::Position> out;
  mesh::Position mine;
  if (myPosition(mine)) out.push_back(mine);
  const auto& group = node().network();
  for (uint8_t n = 1; n <= mesh::MAX_MEMBERS; n++) {
    if (n != group.me && node().member(n).hasPosition) out.push_back(node().member(n).position);
  }
  return out;
}

double lat(const mesh::Position& p) { return p.latE7 / 1e7; }
double lon(const mesh::Position& p) { return p.lonE7 / 1e7; }

// Cohen-Sutherland: the part of a line inside the box, or false. Keeps far-off
// points from turning into very long lines to draw.
bool clipSegment(double& x1, double& y1, double& x2, double& y2, const double xmin, const double ymin,
                 const double xmax, const double ymax) {
  const auto code = [&](const double x, const double y) {
    return (x < xmin ? 1 : 0) | (x > xmax ? 2 : 0) | (y < ymin ? 4 : 0) | (y > ymax ? 8 : 0);
  };
  int c1 = code(x1, y1), c2 = code(x2, y2);
  for (int i = 0; i < 8; i++) {
    if (!(c1 | c2)) return true;
    if (c1 & c2) return false;
    const int out = c1 ? c1 : c2;
    double x = 0, y = 0;
    if (out & 8) {
      x = x1 + (x2 - x1) * (ymax - y1) / (y2 - y1);
      y = ymax;
    } else if (out & 4) {
      x = x1 + (x2 - x1) * (ymin - y1) / (y2 - y1);
      y = ymin;
    } else if (out & 2) {
      y = y1 + (y2 - y1) * (xmax - x1) / (x2 - x1);
      x = xmax;
    } else {
      y = y1 + (y2 - y1) * (xmin - x1) / (x2 - x1);
      x = xmin;
    }
    if (out == c1) {
      x1 = x;
      y1 = y;
      c1 = code(x1, y1);
    } else {
      x2 = x;
      y2 = y;
      c2 = code(x2, y2);
    }
  }
  return false;
}

// A round length for the scale bar: 1, 2 or 5 times a power of ten, at most max metres.
double roundLength(const double max) {
  double unit = 1;
  while (unit * 10 <= max) unit *= 10;
  for (const double k : {5.0, 2.0, 1.0}) {
    if (k * unit <= max) return k * unit;
  }
  return unit;
}

}  // namespace

void MapActivity::onEnter() {
  Activity::onEnter();
  const std::string path = gpx::activeRoute();
  if (!path.empty() && gpx::read(path, route)) {
    routeName = path.substr(path.rfind('/') + 1, path.size() - path.rfind('/') - 5);
  }
  mesh::Position mine;
  if (myPosition(mine)) {
    centerLat = lat(mine);
    centerLon = lon(mine);
    haveCenter = true;
  } else {
    fitAll();
    // Nobody has a position: where the map was last downloaded.
    if (!haveCenter && !route.empty()) {
      centerLat = route.front().lat;
      centerLon = route.front().lon;
      haveCenter = true;
      followMe = false;
    } else if (!haveCenter && maptiles::loadCenter(centerLat, centerLon, zoom)) {
      haveCenter = true;
      followMe = false;
    }
  }
  requestUpdate();
}

void MapActivity::onExit() {
  if (downloading) apps::net::off();
  Activity::onExit();
}

// The centre and zoom that show everyone with a position.
void MapActivity::fitAll() {
  const auto all = everyone();
  if (all.empty()) return;
  double minLat = 90, maxLat = -90, minLon = 180, maxLon = -180;
  for (const auto& p : all) {
    minLat = std::min(minLat, lat(p));
    maxLat = std::max(maxLat, lat(p));
    minLon = std::min(minLon, lon(p));
    maxLon = std::max(maxLon, lon(p));
  }
  centerLat = (minLat + maxLat) / 2;
  centerLon = (minLon + maxLon) / 2;
  haveCenter = true;
  followMe = false;
  const int width = renderer.getScreenWidth() - 80;
  const int height = std::max(200, mapBottom - mapTop - 80);
  zoom = maptiles::MIN_ZOOM;
  for (int z = maptiles::MAX_ZOOM; z >= maptiles::MIN_ZOOM; z--) {
    const double w = maptiles::lonToX(maxLon, z) - maptiles::lonToX(minLon, z);
    const double h = maptiles::latToY(minLat, z) - maptiles::latToY(maxLat, z);
    if (w <= width && h <= height) {
      zoom = z;
      break;
    }
  }
}

void MapActivity::press(const Control c) {
  note.clear();
  switch (c) {
    case ZOOM_OUT:
      zoom = std::max(maptiles::MIN_ZOOM, zoom - 1);
      break;
    case ZOOM_IN:
      zoom = std::min(maptiles::MAX_ZOOM, zoom + 1);
      break;
    case ME: {
      // Already following me: the button says "Alle" and shows everyone.
      if (followMe && haveCenter) {
        fitAll();
        break;
      }
      mesh::Position mine;
      if (myPosition(mine)) {
        centerLat = lat(mine);
        centerLon = lon(mine);
        haveCenter = followMe = true;
      } else {
        note = "Venter på egen posisjon";
      }
      break;
    }
    case ROUTE:
      activityManager.replaceActivity(std::make_unique<RoutesActivity>(renderer, mappedInput));
      return;
    case DOWNLOAD: {
      // A place to download around ("Oslo"), or empty for around the middle.
      auto keyboard = std::make_unique<KeyboardEntryActivity>(
          renderer, mappedInput, haveCenter ? "Sted (tomt: rundt midten)" : "Hvilket sted?", "", 60, InputType::Text);
      startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
        if (result.isCancelled) return;
        const std::string place = std::get<KeyboardResult>(result.data).text;
        if (!place.empty()) {
          std::string name, err;
          double la = 0, lo = 0;
          if (!maptiles::findPlace(place, la, lo, name, err)) {
            note = "Fant ikke stedet: " + err;
            requestUpdate();
            return;
          }
          centerLat = la;
          centerLon = lo;
          haveCenter = true;
          followMe = false;
          zoom = 12;
        } else if (!haveCenter) {
          return;
        }
        startDownload();
      });
      return;
    }
    default:
      break;
  }
  requestUpdate();
}

void MapActivity::startDownload() {
  maptiles::saveCenter(centerLat, centerLon, zoom);
  queue = maptiles::missingAround(centerLat, centerLon);
  if (queue.empty()) {
    note = "Kartet her er alt lagret";
  } else {
    downloading = true;
    done = 0;
    failures = 0;
  }
  requestUpdate();
}

void MapActivity::downloadNext() {
  if (done >= queue.size()) {
    stopDownload("Kartet er lagret: " + std::to_string(queue.size()) + " kartbiter");
    return;
  }
  const maptiles::Tile& t = queue[done];
  const std::string path = maptiles::path(t);
  Storage.mkdir(path.substr(0, path.rfind('/')).c_str());
  std::string err;
  if (apps::net::download(maptiles::url(t), path, err)) {
    failures = 0;
  } else if (++failures >= 5) {
    stopDownload("Fikk ikke hentet kartet: " + err);
    return;
  }
  done++;
  if (done % 10 == 0 || done == queue.size()) requestUpdate();
}

void MapActivity::stopDownload(const std::string& why) {
  downloading = false;
  queue.clear();
  queue.shrink_to_fit();
  apps::net::off();
  note = why;
  requestUpdate();
}

void MapActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back) || mappedInput.wasHomeGesture()) {
    activityManager.goHome();
    return;
  }
  int x = 0, y = 0;
  const bool tapped = mappedInput.wasScreenTapped(x, y);
  if (downloading) {
    if (tapped) {
      stopDownload("Stoppet etter " + std::to_string(done) + " av " + std::to_string(queue.size()) + " kartbiter");
    } else {
      downloadNext();
    }
    return;
  }
  if (tapped && y >= toggleY) {
    MESH_SETTINGS.onTrip = MESH_SETTINGS.onTrip ? 0 : 1;
    SETTINGS.saveToFile();
    node().startCheck();
    requestUpdate();
    return;
  }
  if (tapped) {
    for (int c = 0; c < CONTROLS; c++) {
      if (controls[c].contains(x, y)) {
        press(Control(c));
        return;
      }
    }
    for (const auto& [n, box] : taps) {
      if (box.contains(x, y)) {
        activityManager.replaceActivity(std::make_unique<PersonActivity>(renderer, mappedInput, n));
        return;
      }
    }
    if (haveCenter && y >= mapTop && y < mapBottom) {
      // The tapped point becomes the centre.
      const double wx = maptiles::lonToX(centerLon, zoom) + (x - renderer.getScreenWidth() / 2);
      const double wy = maptiles::latToY(centerLat, zoom) + (y - (mapTop + mapBottom) / 2);
      centerLon = maptiles::xToLon(wx, zoom);
      centerLat = maptiles::yToLat(wy, zoom);
      followMe = false;
      note.clear();
      requestUpdate();
      return;
    }
  }
  if (mappedInput.wasReleased(Button::Confirm)) {
    MESH_SETTINGS.onTrip = MESH_SETTINGS.onTrip ? 0 : 1;
    SETTINGS.saveToFile();
    node().startCheck();
    requestUpdate();
    return;
  }
  // New positions, or once a minute for the ages.
  if (node().changes() != shownChanges || millis() - drawnAt > 60000) {
    mesh::Position mine;
    if (followMe && myPosition(mine)) {
      centerLat = lat(mine);
      centerLon = lon(mine);
      haveCenter = true;
    }
    requestUpdate();
  }
}

void MapActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  shownChanges = node().changes();
  drawnAt = millis();
  renderer.clearScreen();
  mapTop = meshui::drawTitle(renderer, "Kart");
  toggleY = height - 90;
  mapBottom = toggleY - CONTROL_H - 2 * GAP;
  const int mapH = mapBottom - mapTop;
  const auto& group = node().network();
  taps.clear();

  // The map pieces, then white over what hangs outside the map.
  int tiles = 0;
  const double left = maptiles::lonToX(centerLon, zoom) - width / 2.0;
  const double top = maptiles::latToY(centerLat, zoom) - mapH / 2.0;
  if (haveCenter) {
    const int s = maptiles::SIZE;
    for (int tx = int(std::floor(left / s)); tx * s < left + width; tx++) {
      for (int ty = int(std::floor(top / s)); ty * s < top + mapH; ty++) {
        if (tx < 0 || ty < 0 || tx >= (1 << zoom) || ty >= (1 << zoom)) continue;
        const maptiles::Tile t{uint8_t(zoom), uint32_t(tx), uint32_t(ty)};
        if (maptiles::draw(renderer, t, int(std::lround(tx * s - left)), mapTop + int(std::lround(ty * s - top)))) {
          tiles++;
        }
      }
    }
  }
  renderer.fillRect(0, 0, width, mapTop, false);
  renderer.fillRect(0, mapBottom, width, height - mapBottom, false);
  meshui::drawTitle(renderer, "Kart");
  renderer.drawLine(0, mapBottom, width, mapBottom, 2, true);

  // A label on white, so it reads on top of the map.
  const auto label = [&](const int x, const int y, const char* text, const int font, const EpdFontFamily::Style style) {
    const int w = renderer.getTextWidth(font, text, style);
    renderer.fillRect(x - 4, y - 2, w + 8, renderer.getLineHeight(font) + 4, false);
    renderer.drawText(font, x, y, text, true, style);
    return w;
  };

  if (!haveCenter) {
    renderer.drawCenteredText(UI_12_FONT_ID, mapTop + mapH / 2 - 20, "Ingen posisjoner ennå", true, EpdFontFamily::BOLD);
  } else {
    // The route (thick) and the trip being recorded (thin), clipped to the map.
    renderer.setClipRect(0, mapTop, width, mapH);
    const auto polyline = [&](const std::vector<gpx::Point>& points, const int thickness) {
      double px = 0, py = 0;
      for (size_t i = 0; i < points.size(); i++) {
        const double x = maptiles::lonToX(points[i].lon, zoom) - left;
        const double y = mapTop + maptiles::latToY(points[i].lat, zoom) - top;
        if (i > 0) {
          double x1 = px, y1 = py, x2 = x, y2 = y;
          if (clipSegment(x1, y1, x2, y2, -10, mapTop - 10, width + 10, mapBottom + 10)) {
            renderer.drawLine(int(x1), int(y1), int(x2), int(y2), thickness, true);
          }
        }
        px = x;
        py = y;
      }
    };
    polyline(route, 4);
    polyline(gpx::tripPoints(), 2);
    renderer.setClipRect(0, 0, width, height);

    // Everyone with a position: a dot and the name. Me: a ring.
    const auto toScreen = [&](const mesh::Position& p, int& sx, int& sy) {
      sx = int(std::lround(maptiles::lonToX(lon(p), zoom) - left));
      sy = mapTop + int(std::lround(maptiles::latToY(lat(p), zoom) - top));
      return sx >= 0 && sx < width && sy >= mapTop && sy < mapBottom;
    };
    for (uint8_t n = 1; n <= mesh::MAX_MEMBERS; n++) {
      const auto& st = node().member(n);
      int sx = 0, sy = 0;
      if (n == group.me || !st.hasPosition || !toScreen(st.position, sx, sy)) continue;
      renderer.fillRoundedRect(sx - 13, sy - 13, 26, 26, 13, Color::White);
      renderer.fillRoundedRect(sx - 9, sy - 9, 18, 18, 9, Color::Black);
      std::string name = group.name(n);
      if (st.sos) name = "SOS " + name;
      const int w = label(sx + 16, sy - 16, name.c_str(), UI_12_FONT_ID, EpdFontFamily::BOLD);
      taps.push_back({n, Box{sx - 30, sy - 30, 60 + w, 60}});
    }
    mesh::Position mine;
    int sx = 0, sy = 0;
    if (myPosition(mine) && toScreen(mine, sx, sy)) {
      renderer.fillRoundedRect(sx - 16, sy - 16, 32, 32, 16, Color::White);
      renderer.drawRoundedRect(sx - 13, sy - 13, 26, 26, 4, 13, true);
      renderer.fillRoundedRect(sx - 4, sy - 4, 8, 8, 4, Color::Black);
    }

    // The scale, bottom left.
    const double metres = roundLength(120 * maptiles::metresPerPixel(centerLat, zoom));
    const int bar = int(metres / maptiles::metresPerPixel(centerLat, zoom));
    const int by = mapBottom - 24;
    renderer.fillRect(SIDE - 8, by - 34, bar + 16 + 60, 46, false);
    renderer.drawLine(SIDE, by, SIDE + bar, by, 4, true);
    renderer.drawLine(SIDE, by - 10, SIDE, by + 2, 3, true);
    renderer.drawLine(SIDE + bar, by - 10, SIDE + bar, by + 2, 3, true);
    renderer.drawText(SMALL_FONT_ID, SIDE, by - 32, meshui::distanceText(metres).c_str());

    if (!route.empty()) {
      mesh::Position me;
      const double left_m = myPosition(me) ? gpx::remaining(route, lat(me), lon(me)) : gpx::length(route);
      const std::string text = routeName + " · " + meshui::distanceText(left_m) + (myPosition(me) ? " igjen" : "");
      label(SIDE, mapTop + 12, text.c_str(), UI_10_FONT_ID, EpdFontFamily::BOLD);
    }

    if (tiles == 0 && !downloading) {
      const int boxY = mapTop + 56;  // above the middle, where I am; below the route line
      renderer.fillRoundedRect(SIDE, boxY, width - 2 * SIDE, 110, 14, Color::White);
      renderer.drawRoundedRect(SIDE, boxY, width - 2 * SIDE, 110, 2, 14, true);
      renderer.drawCenteredText(UI_12_FONT_ID, boxY + 18, "Ingen kart lagret her", true, EpdFontFamily::BOLD);
      renderer.drawCenteredText(UI_10_FONT_ID, boxY + 60, "«Last ned» henter kartet rundt midten");
    }
  }

  if (downloading) {
    const int boxY = mapTop + mapH / 2 - 70;
    renderer.fillRoundedRect(SIDE, boxY, width - 2 * SIDE, 140, 14, Color::White);
    renderer.drawRoundedRect(SIDE, boxY, width - 2 * SIDE, 140, 2, 14, true);
    renderer.drawCenteredText(UI_12_FONT_ID, boxY + 18, "Laster ned kartet", true, EpdFontFamily::BOLD);
    const std::string count = std::to_string(done) + " av " + std::to_string(queue.size()) + " kartbiter";
    renderer.drawCenteredText(UI_10_FONT_ID, boxY + 58, count.c_str());
    renderer.drawCenteredText(UI_10_FONT_ID, boxY + 92, "Trykk for å stoppe");
  } else if (!note.empty()) {
    label(SIDE, mapTop + (route.empty() ? 12 : 48), note.c_str(), UI_10_FONT_ID, EpdFontFamily::REGULAR);
  }

  // − + Meg Alle Last ned
  const char* names[CONTROLS] = {"−", "+", followMe && haveCenter ? "Alle" : "Meg", "Rute", "Last ned"};
  const int small = 70;
  const int wide = (width - 2 * SIDE - 2 * small - 4 * GAP) / 3;
  int cx = SIDE;
  const int cy = mapBottom + GAP;
  for (int c = 0; c < CONTROLS; c++) {
    const int w = c < 2 ? small : wide;
    controls[c] = Box{cx, cy, w, CONTROL_H};
    renderer.drawRoundedRect(cx, cy, w, CONTROL_H, 2, 12, true);
    const int tw = renderer.getTextWidth(UI_12_FONT_ID, names[c], EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, cx + (w - tw) / 2, cy + 18, names[c], true, EpdFontFamily::BOLD);
    cx += w + GAP;
  }

  const bool on = MESH_SETTINGS.onTrip;
  char text[48];
  snprintf(text, sizeof(text), on ? "På tur: deler posisjon hvert %u. min" : "Hjemme: deler ikke posisjon",
           static_cast<unsigned>(MESH_SETTINGS.positionMinutes));
  if (on) {
    renderer.fillRoundedRect(SIDE, toggleY + 10, width - 2 * SIDE, 64, 14, Color::Black);
  } else {
    renderer.drawRoundedRect(SIDE, toggleY + 10, width - 2 * SIDE, 64, 2, 14, true);
  }
  const int lw = renderer.getTextWidth(UI_12_FONT_ID, text, EpdFontFamily::BOLD);
  renderer.drawText(UI_12_FONT_ID, (width - lw) / 2, toggleY + 28, text, !on, EpdFontFamily::BOLD);
  renderer.displayBuffer(downloading ? HalDisplay::FAST_REFRESH : HalDisplay::HALF_REFRESH);
}

// --- One person ----------------------------------------------------------------

PersonActivity::PersonActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const uint8_t member)
    : Activity("Person", renderer, mappedInput), member(member) {}

void PersonActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void PersonActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back) || mappedInput.wasHomeGesture()) {
    activityManager.replaceActivity(std::make_unique<MapActivity>(renderer, mappedInput));
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasReleased(Button::Confirm) || (mappedInput.wasScreenTapped(x, y) && y >= writeY)) {
    activityManager.replaceActivity(std::make_unique<ChatActivity>(renderer, mappedInput, member));
    return;
  }
  // A new position, or once a minute for the ages.
  if (node().changes() != shownChanges || millis() - drawnAt > 60000) requestUpdate();
}

void PersonActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  shownChanges = node().changes();
  drawnAt = millis();
  const auto& net = node().network();
  const auto& st = node().member(member);
  renderer.clearScreen();
  int y = meshui::drawTitle(renderer, net.name(member)) + 24;

  mesh::Position mine;
  const bool haveMine = myPosition(mine);
  std::vector<std::string> lines;
  if (st.sos) lines.push_back("SOS er aktiv");
  if (!st.hasPosition) {
    renderer.drawCenteredText(UI_12_FONT_ID, y + 40, "Ingen posisjon ennå", true, EpdFontFamily::BOLD);
    y += 120;
  } else if (!haveMine) {
    renderer.drawCenteredText(UI_12_FONT_ID, y + 40, "Venter på din egen posisjon", true, EpdFontFamily::BOLD);
    y += 120;
  } else {
    // How far, big, and an arrow on a small compass (north up).
    const double d = meshui::distanceM(mine, st.position);
    const double b = meshui::bearingDeg(mine, st.position);
    const std::string far = meshui::distanceText(d);
    const int cx = width / 2, cy = y + 130, r = 110;
    renderer.drawArc(r, cx, cy, 1, 1, 2, true);
    renderer.drawArc(r, cx, cy, -1, 1, 2, true);
    renderer.drawArc(r, cx, cy, 1, -1, 2, true);
    renderer.drawArc(r, cx, cy, -1, -1, 2, true);
    renderer.drawCenteredText(UI_10_FONT_ID, cy - r - 28, "N", true, EpdFontFamily::BOLD);
    const double a = b * M_PI / 180.0;
    const double ux = std::sin(a), uy = -std::cos(a);
    const int tipX = cx + int((r - 12) * ux), tipY = cy + int((r - 12) * uy);
    const int baseX = cx + int((r - 52) * ux), baseY = cy + int((r - 52) * uy);
    renderer.drawLine(cx - int(40 * ux), cy - int(40 * uy), baseX, baseY, 6, true);
    const int xs[] = {tipX, baseX + int(18 * uy), baseX - int(18 * uy)};
    const int ys[] = {tipY, baseY - int(18 * ux), baseY + int(18 * ux)};
    renderer.fillPolygon(xs, ys, 3);
    y = cy + r + 30;
    renderer.drawCenteredText(UI_12_FONT_ID, y, far.c_str(), true, EpdFontFamily::BOLD);
    char way[48];
    snprintf(way, sizeof(way), "%s (%d°)", meshui::directionText(b), int(b + 0.5) % 360);
    renderer.drawCenteredText(UI_12_FONT_ID, y + 40, way);
    y += 100;
  }
  if (st.hasPosition) {
    const std::string when = meshui::timeText(st.position.time);
    const std::string ago = meshui::agoText(st.position.time);
    lines.push_back("Posisjonen er fra " + when + (ago.empty() ? "" : " · " + ago));
    if (st.position.altitude) lines.push_back("Høyde " + std::to_string(st.position.altitude) + " moh");
    lines.push_back(meshui::coordinatesText(st.position));
  }
  if (st.battery) lines.push_back("Batteri " + std::to_string(st.battery) + " %");
  if (st.heardAtMs) {
    const uint32_t minutes = (millis() - st.heardAtMs) / 60000;
    lines.push_back("Hørt direkte " + (minutes ? std::to_string(minutes) + " min siden" : std::string("nå nettopp")) +
                    " · signal " + std::to_string(st.rssi) + " dBm");
  } else {
    lines.push_back("Ikke hørt direkte (bare gjennom andre eller serveren)");
  }
  for (const auto& line : lines) {
    renderer.drawText(UI_10_FONT_ID, SIDE, y, line.c_str());
    y += 36;
  }

  writeY = height - 110;
  renderer.fillRoundedRect(SIDE, writeY + 10, width - 2 * SIDE, 64, 14, Color::Black);
  const std::string label = std::string("Skriv til ") + net.name(member);
  const int lw = renderer.getTextWidth(UI_12_FONT_ID, label.c_str(), EpdFontFamily::BOLD);
  renderer.drawText(UI_12_FONT_ID, (width - lw) / 2, writeY + 28, label.c_str(), false, EpdFontFamily::BOLD);
  renderer.displayBuffer();
}
