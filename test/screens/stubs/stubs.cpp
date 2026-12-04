// What the screens need from the rest of the firmware, made small for the
// computer: the activity manager (records what would open next), the buttons
// (nothing pressed), the radio and GPS (driven by screens.cpp), settings files.

#include <HalDisplay.h>
#include <PersistableStore.h>

#include <random>

#include "Stubs.h"
#include "apps/reader/ReaderSettings.h"
#include "core/WaddleSettings.h"
#include "core/MappedInputManager.h"
#include "core/activities/Activity.h"
#include "core/activities/ActivityManager.h"
#include "core/activities/RenderLock.h"
#include "services/mesh/MeshGps.h"
#include "services/mesh/MeshRadio.h"

// --- The simulated world (test/sim/stubs) -------------------------------------

namespace sim {
uint32_t nowMs = 1000;
uint32_t nowUnix = 0;
std::string rootDir;
std::mt19937 rng(7);
bool wifiAvailable = false;
bool wifiOn = false;
std::vector<std::vector<uint8_t>> rxQueue;
std::vector<std::vector<uint8_t>> sent;
mesh::gps::Fix fix;
int httpExchange(const std::string&, std::string&, std::string&) { return -1; }
}  // namespace sim

// Every time() in the firmware code (linked with -Wl,--wrap=time).
extern "C" time_t __wrap_time(time_t* out) {
  if (out) *out = sim::nowUnix;
  return sim::nowUnix;
}

namespace mesh::radio {
static bool up = false;
bool begin(const LoraParams&) { return up = true; }
bool isUp() { return up; }
bool receive(Received& out) {
  if (sim::rxQueue.empty()) return false;
  const auto p = sim::rxQueue.front();
  sim::rxQueue.erase(sim::rxQueue.begin());
  out.len = p.size();
  memcpy(out.data, p.data(), p.size());
  out.rssi = -90;
  out.snr = 5;
  return true;
}
bool send(const uint8_t* data, size_t len) {
  sim::sent.emplace_back(data, data + len);
  return true;
}
void pause() {}
void resume() {}
bool paused() { return false; }
int irqPin() { return 10; }
void rearm() {}
void end() { up = false; }
}  // namespace mesh::radio

namespace mesh::gps {
static bool isAwake = false;
void wake() { isAwake = true; }
void poll() {}
void sleep() { isAwake = false; }
bool awake() { return isAwake; }
const Fix& lastFix() { return sim::fix; }
uint32_t lastFixAtMs() { return sim::nowMs; }
const char* model() { return "sim"; }
}  // namespace mesh::gps

// --- Display -------------------------------------------------------------------

HalDisplay display;

// --- Activities ------------------------------------------------------------------

std::unique_ptr<Activity> sim::opened;

ActivityManager::ActivityManager(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : renderer(renderer), mappedInput(mappedInput) {}
ActivityManager::~ActivityManager() = default;
void ActivityManager::renderTaskLoop() { std::abort(); }
void ActivityManager::replaceActivity(std::unique_ptr<Activity>&& a) { sim::opened = std::move(a); }
void ActivityManager::pushActivity(std::unique_ptr<Activity>&& a) { sim::opened = std::move(a); }
void ActivityManager::popActivity() {}
void ActivityManager::goHome(bool) {}
void ActivityManager::goToFileTransfer() {}
void ActivityManager::goToLibrary() {}
void ActivityManager::goToSettings(SettingsSection) {}
void ActivityManager::goToReader(std::string, bool) {}
void ActivityManager::requestUpdate(bool) {}
void ActivityManager::requestUpdateAndWait() {}

// Not recursive, as on the device: taking it twice on one task hangs the unit,
// so here it stops the simulator with a message instead.
namespace {
bool renderLockHeld = false;
}
RenderLock::RenderLock(Mode) : isLocked(true) {
  if (renderLockHeld) {
    std::fprintf(stderr, "RenderLock taken twice on one task: this hangs the device\n");
    std::abort();
  }
  renderLockHeld = true;
}
RenderLock::RenderLock(Activity&) : RenderLock(Mode::Blocking) {}
RenderLock::~RenderLock() { unlock(); }
void RenderLock::unlock() {
  if (isLocked) renderLockHeld = false;
  isLocked = false;
}
bool RenderLock::peek() { return renderLockHeld; }
bool RenderLock::heldHere() { return renderLockHeld; }

// Nothing is pressed; a tap only when screens.cpp asks for one.
namespace {
bool tapPending = false;
int tapX = 0, tapY = 0;
}  // namespace
void sim::tap(const int x, const int y) {
  tapPending = true;
  tapX = x;
  tapY = y;
}
bool MappedInputManager::wasScreenTapped(int& x, int& y) const {
  if (!tapPending) return false;
  tapPending = false;
  x = tapX;
  y = tapY;
  return true;
}
bool MappedInputManager::wasPressed(Button) const { return false; }
bool MappedInputManager::wasReleased(Button) const { return false; }
bool MappedInputManager::isPressed(Button) const { return false; }
bool MappedInputManager::hasTouch() const { return true; }
bool MappedInputManager::wasScreenTouchDown(int&, int&) const { return false; }
bool MappedInputManager::isScreenTouchHeld(int&, int&) const { return false; }
bool MappedInputManager::wasHomeGesture() const { return false; }
bool MappedInputManager::wasBackGesture() const { return false; }
bool MappedInputManager::wasScreenTouchPressed(int&, int&) const { return false; }
bool MappedInputManager::wasScreenTouchReleased() const { return false; }
bool MappedInputManager::wasScreenLongPress(int&, int&) const { return false; }
MappedInputManager::SwipeDir MappedInputManager::wasSwipe(int*, int*) const { return SwipeDir::None; }
unsigned long MappedInputManager::getHeldTime() const { return 0; }
MappedInputManager::Labels MappedInputManager::mapLabels(const char* back, const char* confirm, const char* previous,
                                                         const char* next) const {
  return {back, confirm, previous, next};
}

// --- Settings: defaults, never saved -----------------------------------------------

void WaddleSettings::toJson(JsonDocument&) const {}
bool PersistableStoreBase::writeDocToFile(const char*, const JsonDocument&) { return true; }
ReaderSettings::StatusBarSpec ReaderSettings::statusBarSpec() const { return {}; }

// --- uzlib checksums (only for zlib/gzip streams; fonts are raw deflate) ---------

extern "C" uint32_t uzlib_adler32(const void*, unsigned int, uint32_t prev) { return prev; }
extern "C" uint32_t uzlib_crc32(const void*, unsigned int, uint32_t crc) { return crc; }

// The screens behind the settings rows are not drawn here.
#include "products/t5s3/T5SettingsActivity.h"
void openT5Setting(T5SettingsActivity::Row) {}
// Apper: the T5's built-in rows (T5SettingsLinks.cpp), and the web for script
// apps read from this checkout's apps/ folder instead of GitHub.
#include <filesystem>
#include <fstream>
#include <sstream>

#include "apps/store/AppNet.h"
#include "apps/store/AppStore.h"
const std::vector<apps::Builtin>& apps::builtins() {
  static const std::vector<Builtin> list = {{"Beredskap", "Nødnumre, førstehjelp og egenberedskap"},
                                            {"Wikipedia", "Fra minnekortet, uten nett"},
                                            {"Bøker", "Biblioteket på minnekortet"},
                                            {"Nyheter", "NRK, hentes når du åpner den"},
                                            {"Filoverføring", "For waddle mesh check og bøker fra PC-en"}};
  return list;
}
void apps::openBuiltin(size_t) {}
bool apps::net::get(const std::string& url, std::string& body, size_t, std::string& err, const std::string&) {
  // .../waddle/<path>: sd/web/<path> when the screen sets one up, else this checkout's.
  // Any other https://<host>/<path>?query: sd/web/<host>/<path>.
  const size_t at = url.find("/waddle/");
  std::string path;
  if (at != std::string::npos) {
    path = url.substr(at + 8);
  } else if (url.rfind("https://", 0) == 0) {
    path = url.substr(8, url.find('?') == std::string::npos ? std::string::npos : url.find('?') - 8);
  }
  std::ifstream in(std::filesystem::exists(sim::rootDir + "/web/" + path) ? sim::rootDir + "/web/" + path : path);
  if (!in) {
    err = "ikke i simulatoren";
    return false;
  }
  std::stringstream text;
  text << in.rdbuf();
  body = text.str();
  return true;
}
bool apps::net::download(const std::string&, const std::string&, std::string& err) {
  err = "ikke i simulatoren";
  return false;
}
bool apps::net::online(std::string& err) {
  err = "ikke i simulatoren";
  return false;
}
void apps::net::off() {}

// Kart: a stand-in for the PNG decoder. The real tiles cannot be fetched here,
// so a stored tile is drawn as light grey with a few "roads" and "contours".
#include <Epub/converters/PngToFramebufferConverter.h>

#include <algorithm>
bool PngToFramebufferConverter::decodeToFramebuffer(const std::string& path, GfxRenderer& renderer,
                                                    const RenderConfig& config) {
  if (!Storage.exists(path.c_str())) return false;
  const int x = config.x, y = config.y, s = config.maxWidth;
  const int w = renderer.getScreenWidth(), h = renderer.getScreenHeight();
  const auto clipLine = [&](int x1, int y1, int x2, int y2, int width) {
    if (std::max(x1, x2) < 0 || std::min(x1, x2) >= w || std::max(y1, y2) < 0 || std::min(y1, y2) >= h) return;
    renderer.drawLine(std::clamp(x1, 0, w - 1), std::clamp(y1, 0, h - 1), std::clamp(x2, 0, w - 1),
                      std::clamp(y2, 0, h - 1), width, true);
  };
  const int x0 = std::max(0, x), y0 = std::max(0, y);
  const int x1 = std::min(w, x + s), y1 = std::min(h, y + s);
  if (x1 > x0 && y1 > y0) renderer.fillRectDither(x0, y0, x1 - x0, y1 - y0, Color::LightGray);
  for (int k = 1; k < 4; k++) clipLine(x, y + k * s / 4 + 20, x + s, y + k * s / 4 - 10, 1);
  clipLine(x + s / 3, y, x + s / 2, y + s, 3);
  clipLine(x, y + s / 2, x + s, y + s / 2 + 30, 2);
  return true;
}
bool PngToFramebufferConverter::getDimensionsStatic(const std::string&, ImageDimensions& out) {
  out = {256, 256};
  return true;
}
bool PngToFramebufferConverter::supportsFormat(const std::string&) { return true; }

// Wikipedia → Oppdater: Kiwix cannot be reached here.
#include "apps/wiki/WikiUpdate.h"
bool wiki::latestName(std::string&, std::string& err) {
  err = "ikke i simulatoren";
  return false;
}
std::string wiki::edition(const std::string& name) { return name.size() >= 30 ? name.substr(wiki::PREFIX_LENGTH, 7) : ""; }
bool wiki::downloadPiece(const std::string&, size_t&, size_t&, bool&, std::string& err) {
  err = "ikke i simulatoren";
  return false;
}
size_t wiki::partSize(const std::string&) { return 0; }
