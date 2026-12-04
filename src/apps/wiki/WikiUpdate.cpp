#include "WikiUpdate.h"

#include <HalStorage.h>

#include <cstring>

#include "apps/store/AppNet.h"
#include "core/network/HttpDownloader.h"

namespace wiki {

namespace {
constexpr const char* DIR = "/Wiki";
constexpr size_t PIECE = 4 * 1024 * 1024;  // a few seconds each: the screen and "Stopp" keep working
}  // namespace

namespace {
bool ours(const std::string& name) {
  for (const char* p : NAME_PREFIXES) {
    if (name.rfind(p, 0) == 0) return true;
  }
  return false;
}
}  // namespace

std::string edition(const std::string& name) {
  if (!ours(name) || name.size() < PREFIX_LENGTH + 7) return "";
  return name.substr(PREFIX_LENGTH, 7);
}

bool latestName(std::string& name, std::string& err) {
  if (!apps::net::online(err)) return false;
  // Kiwix's file list: the newest "wikipedia_no_all_nopic_YYYY-MM.zim" in it.
  std::string carry;
  std::string best;
  const bool ok = HttpDownloader::fetchUrl(KIWIX_DIR, [&](const uint8_t* data, const size_t len) {
    carry.append(reinterpret_cast<const char*>(data), len);
    for (const char* prefix : NAME_PREFIXES) {
      size_t at = 0;
      while ((at = carry.find(prefix, at)) != std::string::npos) {
        if (at + PREFIX_LENGTH + 11 > carry.size()) break;
        const std::string candidate = carry.substr(at, PREFIX_LENGTH + 11);
        if (candidate.compare(PREFIX_LENGTH + 7, 4, ".zim") == 0 && edition(candidate) > edition(best)) {
          best = candidate;
        }
        at += PREFIX_LENGTH;
      }
    }
    // Keep only the end, where a name may be cut in two.
    if (carry.size() > 64) carry.erase(0, carry.size() - 64);
    return true;
  });
  if (!ok || best.empty()) {
    err = ok ? "fant ingen norsk Wikipedia hos Kiwix" : "fikk ikke kontakt med Kiwix";
    return false;
  }
  name = best;
  return true;
}

size_t partSize(const std::string& name) {
  const std::string part = std::string(DIR) + "/" + name + ".part";
  if (!Storage.exists(part.c_str())) return 0;
  HalFile f = Storage.open(part.c_str(), O_RDONLY);
  return f ? f.fileSize() : 0;
}

bool downloadPiece(const std::string& name, size_t& held, size_t& total, bool& done, std::string& err) {
  if (!apps::net::online(err)) return false;
  Storage.mkdir(DIR);
  const std::string path = std::string(DIR) + "/" + name;
  const std::string part = path + ".part";
  const auto result = HttpDownloader::appendToFile(std::string(KIWIX_DIR) + name, part, PIECE, held, total, done);
  if (result != HttpDownloader::OK) {
    err = "nedlastingen stoppet, prøv igjen";
    return false;
  }
  if (!done) return true;
  // Whole: in place of the older editions.
  if (!Storage.replaceFile(part.c_str(), path.c_str())) {
    err = "fikk ikke lagret filen";
    return false;
  }
  for (const auto& f : Storage.listFiles(DIR, 50)) {
    const std::string other = f.c_str();
    if (other != name && ours(other)) Storage.remove((std::string(DIR) + "/" + other).c_str());
  }
  return true;
}

}  // namespace wiki
