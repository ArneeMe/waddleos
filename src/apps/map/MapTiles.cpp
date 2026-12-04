#include "MapTiles.h"

#include <ArduinoJson.h>
#include <HalStorage.h>

#include <Epub/converters/PngToFramebufferConverter.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "apps/store/AppNet.h"

namespace maptiles {

namespace {
constexpr double K_PI = 3.14159265358979323846;
double world(const int z) { return double(SIZE) * double(1u << z); }
}  // namespace

double lonToX(const double lon, const int z) { return (lon + 180.0) / 360.0 * world(z); }
double latToY(const double lat, const int z) {
  const double s = std::sin(lat * K_PI / 180.0);
  return (0.5 - std::log((1 + s) / (1 - s)) / (4 * K_PI)) * world(z);
}
double xToLon(const double x, const int z) { return x / world(z) * 360.0 - 180.0; }
double yToLat(const double y, const int z) {
  const double n = K_PI - 2.0 * K_PI * y / world(z);
  return 180.0 / K_PI * std::atan(std::sinh(n));
}
double metresPerPixel(const double lat, const int z) {
  return 40075016.686 * std::cos(lat * K_PI / 180.0) / world(z);
}

std::string path(const Tile& t) {
  return "/Kart/" + std::to_string(t.z) + "/" + std::to_string(t.x) + "/" + std::to_string(t.y) + ".png";
}
std::string url(const Tile& t) {
  return "https://cache.kartverket.no/v1/wmts/1.0.0/topograatone/default/webmercator/" + std::to_string(t.z) + "/" +
         std::to_string(t.y) + "/" + std::to_string(t.x) + ".png";
}
bool have(const Tile& t) { return Storage.exists(path(t).c_str()); }

bool draw(GfxRenderer& renderer, const Tile& t, const int x, const int y) {
  if (!have(t)) return false;
  RenderConfig config;
  config.x = x;
  config.y = y;
  config.maxWidth = SIZE;
  config.maxHeight = SIZE;
  config.useExactDimensions = true;
  config.useGrayscale = false;  // dithered to black and white
  PngToFramebufferConverter png;
  return png.decodeToFramebuffer(path(t), renderer, config);
}

std::vector<Tile> missingAround(const double lat, const double lon) {
  std::vector<Tile> out;
  for (int z = MIN_ZOOM; z <= MAX_ZOOM; z++) {
    const double radius = (z >= 13 ? 5000.0 : 15000.0) / metresPerPixel(lat, z);
    const double cx = lonToX(lon, z), cy = latToY(lat, z);
    const uint32_t last = (1u << z) - 1;
    const auto tile = [&](const double p) { return uint32_t(std::max(0.0, std::min(double(last), p / SIZE))); };
    for (uint32_t tx = tile(cx - radius); tx <= tile(cx + radius); tx++) {
      for (uint32_t ty = tile(cy - radius); ty <= tile(cy + radius); ty++) {
        const Tile t{uint8_t(z), tx, ty};
        if (!have(t)) out.push_back(t);
      }
    }
  }
  return out;
}

namespace {
std::string urlEncode(const std::string& text) {
  std::string out;
  char hex[4];
  for (const unsigned char ch : text) {
    if (isalnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == '~') {
      out += char(ch);
    } else {
      snprintf(hex, sizeof(hex), "%%%02X", ch);
      out += hex;
    }
  }
  return out;
}
constexpr const char* CENTER_PATH = "/Kart/midten.txt";
}  // namespace

bool findPlace(const std::string& query, double& lat, double& lon, std::string& name, std::string& err) {
  std::string body;
  const std::string url = "https://ws.geonorge.no/stedsnavn/v1/navn?fuzzy=true&utkoordsys=4258&treffPerSide=1&sok=" +
                          urlEncode(query);
  const bool ok = apps::net::get(url, body, 16 * 1024, err);
  apps::net::off();
  if (!ok) return false;
  JsonDocument doc;
  if (deserializeJson(doc, body)) {
    err = "forsto ikke svaret fra Kartverket";
    return false;
  }
  JsonObject hit = doc["navn"][0];
  if (hit.isNull() || hit["representasjonspunkt"].isNull()) {
    err = "fant ikke " + query;
    return false;
  }
  lat = hit["representasjonspunkt"]["nord"] | 0.0;
  lon = hit["representasjonspunkt"]["øst"] | 0.0;
  name = hit["stedsnavn"][0]["skrivemåte"] | query.c_str();
  return lat != 0.0 || lon != 0.0;
}

void saveCenter(const double lat, const double lon, const int zoom) {
  Storage.mkdir("/Kart");
  char text[64];
  snprintf(text, sizeof(text), "%.5f %.5f %d", lat, lon, zoom);
  Storage.writeFile(CENTER_PATH, String(text));
}

bool loadCenter(double& lat, double& lon, int& zoom) {
  if (!Storage.exists(CENTER_PATH)) return false;
  const String text = Storage.readFile(CENTER_PATH);
  return sscanf(text.c_str(), "%lf %lf %d", &lat, &lon, &zoom) == 3;
}

}  // namespace maptiles
