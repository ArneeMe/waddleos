#include "Zim.h"

#include <HalStorage.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>

#define ZSTD_STATIC_LINKING_ONLY  // ZSTD_d_stableOutBuffer
#include <zstd.h>

#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

namespace zim {

namespace {

constexpr uint32_t MAGIC = 72173914;
constexpr uint16_t REDIRECT = 0xFFFF;
constexpr uint64_t NONE = ~uint64_t(0);

uint16_t get16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
uint32_t get32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint64_t get64(const uint8_t* p) { return uint64_t(get32(p)) | uint64_t(get32(p + 4)) << 32; }

// Big buffers in PSRAM on the device.
void* bigAlloc(size_t size) {
#if defined(ESP_PLATFORM)
  return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
  return malloc(size);
#endif
}
void* zstdAlloc(void*, size_t size) { return bigAlloc(size); }
void zstdFree(void*, void* p) { free(p); }

int compare(const char ns, const std::string& path, const Entry& e) {
  if (ns != e.ns) return ns < e.ns ? -1 : 1;
  return path.compare(e.path);
}

// "oslo" -> "Oslo", "ørnes" -> "Ørnes" (æ, ø, å and plain ASCII).
std::string capitalized(const std::string& s) {
  std::string out = s;
  if (out.empty()) return out;
  if (out[0] >= 'a' && out[0] <= 'z') {
    out[0] = char(out[0] - 'a' + 'A');
  } else if (out.size() > 1 && uint8_t(out[0]) == 0xC3 && uint8_t(out[1]) >= 0xA0 && uint8_t(out[1]) <= 0xBE) {
    out[1] = char(uint8_t(out[1]) - 0x20);
  }
  return out;
}

}  // namespace

Archive::~Archive() { close(); }

void Archive::close() {
  free(cluster_);
  cluster_ = nullptr;
  clusterNumber_ = 0xFFFFFFFF;
  clusterSize_ = 0;
  if (dctx_) ZSTD_freeDCtx(static_cast<ZSTD_DCtx*>(dctx_));
  dctx_ = nullptr;
  file_.clear();
  mimes_.clear();
  listCount_ = 0;
  listFilePos_ = 0;
}

bool Archive::readAt(const uint64_t pos, void* buf, const size_t len) {
  HalFile f = Storage.open(file_.c_str(), O_RDONLY);
  if (!f || !f.seek64(pos)) return false;
  const int n = f.read(buf, len);
  if (n < 0) return false;
  if (size_t(n) < len) memset(static_cast<uint8_t*>(buf) + n, 0, len - size_t(n));
  return n > 0;
}

bool Archive::open(const std::string& path) {
  close();
  file_ = path;
  uint8_t h[80];
  if (!readAt(0, h, sizeof(h)) || get32(h) != MAGIC) {
    why_ = "ikke en ZIM-fil";
    file_.clear();
    return false;
  }
  if (get16(h + 4) < 5) {
    why_ = "for gammel ZIM-fil";
    file_.clear();
    return false;
  }
  entryCount_ = get32(h + 24);
  clusterCount_ = get32(h + 28);
  pathPtrPos_ = get64(h + 32);
  const uint64_t titlePtrPos = get64(h + 40);
  clusterPtrPos_ = get64(h + 48);
  mimeListPos_ = get64(h + 56);
  mainPage_ = get32(h + 64);

  char mimes[1024];
  if (readAt(mimeListPos_, mimes, sizeof(mimes) - 1)) {
    mimes[sizeof(mimes) - 1] = 0;
    for (const char* p = mimes; *p && p < mimes + sizeof(mimes) - 1; p += strlen(p) + 1) mimes_.emplace_back(p);
  }

  // The title listing: the newer front-article list, else the old title list.
  Entry list;
  if (find('X', "listing/titleOrdered/v1", list)) {
    uint64_t start = 0, size = 0;
    bool inFile = false;
    if (!blobRange(list, start, size, inFile)) {
      why_ = "fant ikke tittellisten";
      return false;
    }
    listCount_ = uint32_t(size / 4);
    if (inFile) {
      listFilePos_ = start;
    } else {
      listEntry_ = list;  // read from its unpacked cluster each time
    }
  } else if (titlePtrPos != NONE && titlePtrPos != 0) {
    listCount_ = entryCount_;
    listFilePos_ = titlePtrPos;
  } else {
    why_ = "ZIM-filen har ingen tittelliste";
    file_.clear();
    return false;
  }
  return true;
}

bool Archive::entry(const uint32_t index, Entry& out) {
  if (index >= entryCount_) return false;
  uint8_t ptr[8];
  if (!readAt(pathPtrPos_ + uint64_t(index) * 8, ptr, 8)) return false;
  uint8_t d[600];
  if (!readAt(get64(ptr), d, sizeof(d) - 1)) return false;
  d[sizeof(d) - 1] = 0;
  out = Entry{};
  out.index = index;
  out.mime = get16(d);
  out.ns = char(d[3]);
  size_t at = 8;
  if (out.mime == REDIRECT) {
    out.redirect = true;
    out.target = get32(d + 8);
    at = 12;
  } else {
    out.cluster = get32(d + 8);
    out.blob = get32(d + 12);
    at = 16;
  }
  const char* p = reinterpret_cast<const char*>(d + at);
  out.path = p;
  const size_t after = at + out.path.size() + 1;
  out.title = after < sizeof(d) ? reinterpret_cast<const char*>(d + after) : "";
  if (out.title.empty()) out.title = out.path;
  return true;
}

bool Archive::find(const char ns, const std::string& path, Entry& out) {
  uint32_t lo = 0, hi = entryCount_;
  while (lo < hi) {
    const uint32_t mid = lo + (hi - lo) / 2;
    Entry e;
    if (!entry(mid, e)) return false;
    const int c = compare(ns, path, e);
    if (c == 0) {
      out = e;
      return true;
    }
    if (c < 0) {
      hi = mid;
    } else {
      lo = mid + 1;
    }
  }
  return false;
}

bool Archive::mainPage(Entry& out) {
  if (mainPage_ == 0xFFFFFFFF || !entry(mainPage_, out)) return false;
  for (int hops = 0; out.redirect && hops < 5; hops++) {
    if (!entry(out.target, out)) return false;
  }
  return !out.redirect;
}

std::string Archive::mimeType(const uint16_t mime) const { return mime < mimes_.size() ? mimes_[mime] : ""; }

bool Archive::listIndex(const uint32_t position, uint32_t& index) {
  if (position >= listCount_) return false;
  uint8_t b[4];
  if (listFilePos_) {
    if (!readAt(listFilePos_ + uint64_t(position) * 4, b, 4)) return false;
    index = get32(b);
    return true;
  }
  // A packed listing: from its cluster (unpacked once, then kept).
  uint64_t start = 0, size = 0;
  bool inFile = false;
  if (!blobRange(listEntry_, start, size, inFile) || inFile) return false;
  memcpy(b, cluster_ + start + uint64_t(position) * 4, 4);
  index = get32(b);
  return true;
}

bool Archive::article(const uint32_t position, Entry& out) {
  uint32_t index = 0;
  return listIndex(position, index) && entry(index, out);
}

uint32_t Archive::lowerBound(const std::string& prefix) {
  uint32_t lo = 0, hi = listCount_;
  while (lo < hi) {
    const uint32_t mid = lo + (hi - lo) / 2;
    Entry e;
    if (!article(mid, e)) return listCount_;
    if (e.title.compare(prefix) < 0) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return lo;
}

std::vector<Entry> Archive::search(const std::string& query, const size_t max) {
  std::vector<Entry> out;
  if (query.empty()) return out;
  for (const std::string& q : {capitalized(query), query}) {
    for (uint32_t pos = lowerBound(q); pos < listCount_ && out.size() < max; pos++) {
      Entry e;
      if (!article(pos, e) || e.title.compare(0, q.size(), q) != 0) break;
      const bool seen = std::any_of(out.begin(), out.end(), [&](const Entry& o) { return o.index == e.index; });
      if (!seen) out.push_back(e);
    }
    if (q == query) break;
  }
  return out;
}

// The bytes of a blob: in the file (plain cluster) or in cluster_ (packed).
bool Archive::blobRange(const Entry& e, uint64_t& start, uint64_t& size, bool& inFile) {
  if (e.redirect || e.cluster >= clusterCount_) return false;
  uint8_t ptr[8];
  if (!readAt(clusterPtrPos_ + uint64_t(e.cluster) * 8, ptr, 8)) return false;
  const uint64_t pos = get64(ptr);
  uint8_t info = 0;
  if (!readAt(pos, &info, 1)) return false;
  const bool extended = info & 0x10;
  const int w = extended ? 8 : 4;
  const int kind = info & 0x0F;
  if (kind == 0 || kind == 1) {
    uint8_t offs[16];
    if (!readAt(pos + 1 + uint64_t(e.blob) * w, offs, 2 * w)) return false;
    const uint64_t a = extended ? get64(offs) : get32(offs);
    const uint64_t b = extended ? get64(offs + 8) : get32(offs + 4);
    if (b < a) return false;
    start = pos + 1 + a;
    size = b - a;
    inFile = true;
    return true;
  }
  if (kind != 5) {
    why_ = kind == 4 ? "eldre ZIM-fil (xz) som ikke kan leses" : "ukjent pakking i ZIM-filen";
    return false;
  }
  // Unpack until the offset table, then until the end of this blob.
  clusterExtended_ = extended;
  if (!loadCluster(e.cluster, size_t(e.blob + 2) * w)) return false;
  const uint8_t* t = cluster_ + size_t(e.blob) * w;
  const uint64_t a = extended ? get64(t) : get32(t);
  const uint64_t b = extended ? get64(t + 8) : get32(t + 4);
  if (b < a || b > CLUSTER_MAX || !loadCluster(e.cluster, size_t(b))) return false;
  start = a;
  size = b - a;
  inFile = false;
  return true;
}

// Unpacks a zstd cluster into cluster_ until at least needBytes are there.
// The same cluster is kept, so the next article from it is quick.
bool Archive::loadCluster(const uint32_t number, const size_t needBytes) {
  if (number == clusterNumber_ && clusterSize_ >= needBytes) return true;
  if (needBytes > CLUSTER_MAX) {
    why_ = "for stor blokk i ZIM-filen";
    return false;
  }
  if (!cluster_) cluster_ = static_cast<uint8_t*>(bigAlloc(CLUSTER_MAX));
  if (!dctx_) {
    const ZSTD_customMem mem = {zstdAlloc, zstdFree, nullptr};
    dctx_ = ZSTD_createDCtx_advanced(mem);
  }
  if (!cluster_ || !dctx_) {
    why_ = "for lite minne";
    return false;
  }
  auto* d = static_cast<ZSTD_DCtx*>(dctx_);
  ZSTD_DCtx_reset(d, ZSTD_reset_session_and_parameters);
  ZSTD_DCtx_setParameter(d, ZSTD_d_windowLogMax, 27);
  // Unpack straight into cluster_: no separate window buffer of several MB.
  ZSTD_DCtx_setParameter(d, ZSTD_d_stableOutBuffer, 1);
  clusterNumber_ = 0xFFFFFFFF;
  clusterSize_ = 0;

  uint8_t ptr[8];
  if (!readAt(clusterPtrPos_ + uint64_t(number) * 8, ptr, 8)) return false;
  HalFile f = Storage.open(file_.c_str(), O_RDONLY);
  if (!f || !f.seek64(get64(ptr) + 1)) return false;
  // Unpack the whole cluster (up to CLUSTER_MAX): the output buffer must stay
  // the same for the whole frame, so stopping early would mean starting over.
  std::unique_ptr<uint8_t[]> buffer(new (std::nothrow) uint8_t[8192]);
  if (!buffer) return false;
  uint8_t* in = buffer.get();
  ZSTD_outBuffer out = {cluster_, CLUSTER_MAX, 0};
  size_t left = 1;
  while (left != 0) {
    const int n = f.read(in, 8192);
    if (n <= 0) break;
    ZSTD_inBuffer input = {in, size_t(n), 0};
    while (input.pos < input.size) {
      left = ZSTD_decompressStream(d, &out, &input);
      if (ZSTD_isError(left)) {
        why_ = std::string("feil i ZIM-blokk: ") + ZSTD_getErrorName(left);
        return false;
      }
      if (left == 0) break;
      if (out.pos == out.size) {
        why_ = "for stor blokk i ZIM-filen";
        return false;
      }
    }
  }
  clusterNumber_ = number;
  clusterSize_ = out.pos;
  return clusterSize_ >= needBytes;
}

bool Archive::content(const Entry& start, std::string& out, const size_t maxBytes) {
  Entry e = start;
  for (int hops = 0; e.redirect && hops < 5; hops++) {
    if (!entry(e.target, e)) return false;
  }
  uint64_t pos = 0, size = 0;
  bool inFile = false;
  if (!blobRange(e, pos, size, inFile)) return false;
  const size_t n = size_t(std::min<uint64_t>(size, maxBytes));
  out.assign(n, '\0');
  if (inFile) return readAt(pos, &out[0], n);
  memcpy(&out[0], cluster_ + pos, n);
  return true;
}

}  // namespace zim
