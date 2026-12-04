#pragma once

// Routes and trips for Kart, as GPX on the SD card:
// - /Ruter: routes Arne puts there (`waddle add -d /Ruter tur.gpx`), for
//   example from Tur or ut.no. One is the active route, drawn on the map with
//   how far is left.
// - /Turer: the T5's own trips. While "På tur" with a GPS fix it adds a point
//   every 20 m (at most every 10 s) to the day's file. Nothing leaves the unit.

#include <cstdint>
#include <string>
#include <vector>

namespace gpx {

struct Point {
  float lat, lon;
};

constexpr const char* ROUTES = "/Ruter";
constexpr const char* TRIPS = "/Turer";

// The track or route points of a GPX file, at least 15 m apart (at most 5000).
bool read(const std::string& path, std::vector<Point>& out);
double metres(const Point& a, const Point& b);
double length(const std::vector<Point>& points);
// What is left of the route from the point nearest (lat, lon).
double remaining(const std::vector<Point>& points, double lat, double lon);

// The active route: a path under /Ruter or /Turer, or "" for none.
std::string activeRoute();
void setActiveRoute(const std::string& path);

// Every .gpx in /Ruter, then /Turer, newest trips first.
std::vector<std::string> files();

// The trip being recorded: call often (product loop); records only "På tur".
void recordLoop();
// The points of the trip being recorded, for the map.
const std::vector<Point>& tripPoints();

}  // namespace gpx
