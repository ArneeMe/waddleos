#include "MapTiles.h"

#include <HalStorage.h>

#include <Epub/converters/PngToFramebufferConverter.h>

#include <algorithm>
#include <cmath>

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

}  // namespace maptiles
