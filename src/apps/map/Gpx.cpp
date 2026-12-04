#include "Gpx.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>

#include "services/mesh/MeshGps.h"
#include "services/mesh/MeshSettings.h"

namespace gpx {

namespace {

constexpr const char* ACTIVE_PATH = "/Kart/rute.txt";
constexpr const char* TAIL = "</trkseg></trk></gpx>\n";
constexpr size_t MAX_POINTS = 5000;
constexpr double ROUTE_STEP_M = 15;
constexpr double TRIP_STEP_M = 20;
constexpr unsigned long TRIP_EVERY_MS = 10000;

// The number after `name=` in a tag (either quote), or false.
bool attribute(const std::string& tag, const char* name, float& out) {
  const std::string key = std::string(" ") + name + "=";
  const size_t at = tag.find(key);
  if (at == std::string::npos || at + key.size() + 1 >= tag.size()) return false;
  char* end = nullptr;
  out = strtof(tag.c_str() + at + key.size() + 1, &end);
  return end != tag.c_str() + at + key.size() + 1;
}

std::vector<std::string> gpxIn(const char* dir) {
  std::vector<std::string> out;
  for (const auto& f : Storage.listFiles(dir, 200)) {
    const std::string name = f.c_str();
    if (name.size() > 4 && strcasecmp(name.c_str() + name.size() - 4, ".gpx") == 0) {
      out.push_back(std::string(dir) + "/" + name);
    }
  }
  return out;
}

// The trip being recorded.
std::string tripPath;
std::vector<Point> trip;
unsigned long tripAtMs = 0;
uint32_t seenFixMs = 0;

bool appendPoint(const Point& p, const uint32_t when) {
  HalFile f = Storage.open(tripPath.c_str(), O_RDWR);
  if (!f) return false;
  const size_t tail = strlen(TAIL);
  const size_t size = f.fileSize();
  f.seek(size >= tail ? size - tail : size);
  const time_t t = when;
  struct tm utc {};
  gmtime_r(&t, &utc);
  char line[128];
  const int n = snprintf(line, sizeof(line),
                         "<trkpt lat=\"%.6f\" lon=\"%.6f\"><time>%04d-%02d-%02dT%02d:%02d:%02dZ</time></trkpt>\n",
                         p.lat, p.lon, utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min,
                         utc.tm_sec);
  f.write(line, size_t(n));
  f.write(TAIL, tail);
  f.close();
  return true;
}

bool startTrip(const uint32_t when) {
  Storage.mkdir(TRIPS);
  const time_t t = when;
  struct tm local {};
  localtime_r(&t, &local);
  char path[48], name[32];
  strftime(path, sizeof(path), "/Turer/%Y-%m-%d %H-%M.gpx", &local);
  strftime(name, sizeof(name), "Tur %d.%m.%Y", &local);
  std::string head = std::string("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n") +
                     "<gpx version=\"1.1\" creator=\"WaddleOS\" xmlns=\"http://www.topografix.com/GPX/1/1\">\n" +
                     "<trk><name>" + name + "</name><trkseg>\n" + TAIL;
  if (!Storage.writeFile(path, String(head.c_str()))) return false;
  tripPath = path;
  trip.clear();
  trip.reserve(512);
  LOG_INF("TUR", "Recording %s", path);
  return true;
}

}  // namespace

bool read(const std::string& path, std::vector<Point>& out) {
  out.clear();
  HalFile f = Storage.open(path.c_str(), O_RDONLY);
  if (!f) return false;
  std::unique_ptr<char[]> buf(new (std::nothrow) char[1024]);
  if (!buf) return false;
  out.reserve(1024);
  std::string tag;
  tag.reserve(256);
  bool inTag = false;
  int n = 0;
  while ((n = f.read(buf.get(), 1024)) > 0) {
    for (int i = 0; i < n; i++) {
      const char c = buf[i];
      if (c == '<') {
        inTag = true;
        tag.assign(1, c);
      } else if (inTag && c == '>') {
        inTag = false;
        // Track and route points; waypoints are not part of the line.
        if (tag.compare(0, 6, "<trkpt") == 0 || tag.compare(0, 6, "<rtept") == 0) {
          Point p{};
          if (attribute(tag, "lat", p.lat) && attribute(tag, "lon", p.lon) &&
              (out.empty() || metres(out.back(), p) >= ROUTE_STEP_M) && out.size() < MAX_POINTS) {
            out.push_back(p);
          }
        }
      } else if (inTag && tag.size() < 255) {
        tag += c == '\'' ? '"' : (c == '\n' || c == '\t' ? ' ' : c);
      }
    }
  }
  f.close();
  return !out.empty();
}

double metres(const Point& a, const Point& b) {
  constexpr double R = 6371000.0, RAD = 3.14159265358979323846 / 180.0;
  const double x = (b.lon - a.lon) * RAD * std::cos((a.lat + b.lat) / 2 * RAD);
  const double y = (b.lat - a.lat) * RAD;
  return R * std::sqrt(x * x + y * y);
}

double length(const std::vector<Point>& points) {
  double sum = 0;
  for (size_t i = 1; i < points.size(); i++) sum += metres(points[i - 1], points[i]);
  return sum;
}

double remaining(const std::vector<Point>& points, const double lat, const double lon) {
  if (points.empty()) return 0;
  const Point me{float(lat), float(lon)};
  size_t nearest = 0;
  double best = 1e18;
  for (size_t i = 0; i < points.size(); i++) {
    const double d = metres(points[i], me);
    if (d < best) {
      best = d;
      nearest = i;
    }
  }
  double sum = 0;
  for (size_t i = nearest + 1; i < points.size(); i++) sum += metres(points[i - 1], points[i]);
  return sum;
}

std::string activeRoute() {
  if (!Storage.exists(ACTIVE_PATH)) return "";
  const std::string path = Storage.readFile(ACTIVE_PATH).c_str();
  return Storage.exists(path.c_str()) ? path : "";
}

void setActiveRoute(const std::string& path) {
  Storage.mkdir("/Kart");
  if (path.empty()) {
    Storage.remove(ACTIVE_PATH);
  } else {
    Storage.writeFile(ACTIVE_PATH, String(path.c_str()));
  }
}

std::vector<std::string> files() {
  auto routes = gpxIn(ROUTES);
  std::sort(routes.begin(), routes.end());
  auto trips = gpxIn(TRIPS);
  std::sort(trips.rbegin(), trips.rend());  // names are dates: newest first
  routes.insert(routes.end(), trips.begin(), trips.end());
  return routes;
}

void recordLoop() {
  if (!MESH_SETTINGS.onTrip) {
    if (!tripPath.empty()) {
      tripPath.clear();
      trip.clear();
      trip.shrink_to_fit();
    }
    return;
  }
  const auto& fix = mesh::gps::lastFix();
  if (!fix.valid || fix.time < 1600000000 || mesh::gps::lastFixAtMs() == seenFixMs) return;
  seenFixMs = mesh::gps::lastFixAtMs();
  const Point p{float(fix.latE7 / 1e7), float(fix.lonE7 / 1e7)};
  if (!trip.empty() && (millis() - tripAtMs < TRIP_EVERY_MS || metres(trip.back(), p) < TRIP_STEP_M)) return;
  if (tripPath.empty() && !startTrip(fix.time)) return;
  if (!appendPoint(p, fix.time)) return;
  if (trip.size() < MAX_POINTS) trip.push_back(p);
  tripAtMs = millis();
}

const std::vector<Point>& tripPoints() { return trip; }

}  // namespace gpx
