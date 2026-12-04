#pragma once

// Map tiles for Kart: Kartverket's grey topographic map (topograatone), in web
// Mercator, 256 x 256 PNG. They are fetched only when Arne taps "Last ned"
// (the area around the map's centre) and kept on the SD card in
// /Kart/<z>/<x>/<y>.png, so the map works without a net.

#include <cstdint>
#include <string>
#include <vector>

class GfxRenderer;

namespace maptiles {

constexpr int SIZE = 256;
constexpr int MIN_ZOOM = 8;
constexpr int MAX_ZOOM = 15;

struct Tile {
  uint8_t z;
  uint32_t x, y;
};

// World pixel coordinates at zoom z (SIZE << z pixels around).
double lonToX(double lon, int z);
double latToY(double lat, int z);
double xToLon(double x, int z);
double yToLat(double y, int z);
// Metres per pixel at a latitude.
double metresPerPixel(double lat, int z);

std::string path(const Tile& t);
std::string url(const Tile& t);
bool have(const Tile& t);

// Draws a stored tile with its top left at (x, y). False when it is not on the card.
bool draw(GfxRenderer& renderer, const Tile& t, int x, int y);

// The tiles not yet on the card for the area around (lat, lon): 5 km around at
// zoom 13 to 15, 15 km at 8 to 12.
std::vector<Tile> missingAround(double lat, double lon);

// A place by name from Kartverket's place names ("Oslo", "Kikut"), over the
// saved Wi-Fi. False with err set when nothing was found.
bool findPlace(const std::string& query, double& lat, double& lon, std::string& name, std::string& err);

// The map's last centre, kept on the card (/Kart/midten.txt), for when there is
// no position: the area last downloaded.
void saveCenter(double lat, double lon, int zoom);
bool loadCenter(double& lat, double& lon, int& zoom);

}  // namespace maptiles
