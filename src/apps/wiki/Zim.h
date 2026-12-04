#pragma once

// Reads Kiwix ZIM files (https://wiki.openzim.org/wiki/ZIM_file_format)
// straight from the SD card: the Norwegian Wikipedia without pictures
// (wikipedia_nb_all_nopic_*.zim) and any other Kiwix file.
//
// Titles are found in X/listing/titleOrdered/v1 (the front articles sorted by
// title), with a binary search that reads a few entries from the card. An
// article is one blob in a cluster; zstd clusters are unpacked into one PSRAM
// buffer (CLUSTER_MAX), kept for the next article from the same cluster.

#include <cstdint>
#include <string>
#include <vector>

namespace zim {

struct Entry {
  uint32_t index = 0;      // in the path order
  std::string path;
  std::string title;       // the path when the file has none
  bool redirect = false;
  uint32_t target = 0;     // redirect: the entry it points to
  uint32_t cluster = 0, blob = 0;
  uint16_t mime = 0;
  char ns = 0;
};

class Archive {
 public:
  ~Archive();
  // False with why() when it is not a ZIM file this can read.
  bool open(const std::string& path);
  void close();
  const std::string& why() const { return why_; }

  // Front articles (and their redirects) in title order.
  uint32_t articleCount() const { return listCount_; }
  bool article(uint32_t position, Entry& out);
  // The first position whose title is not less than prefix (byte order).
  uint32_t lowerBound(const std::string& prefix);
  // Up to max titles starting with query (also with its first letter in
  // capitals: "oslo" finds "Oslo").
  std::vector<Entry> search(const std::string& query, size_t max);

  bool entry(uint32_t index, Entry& out);
  bool mainPage(Entry& out);
  // The content of an entry, following redirects; at most maxBytes.
  bool content(const Entry& e, std::string& out, size_t maxBytes);
  // An entry by namespace and path ("C", "Oslo"), for links.
  bool find(char ns, const std::string& path, Entry& out);
  std::string mimeType(uint16_t mime) const;

  static constexpr size_t CLUSTER_MAX = 4 * 1024 * 1024;

 private:
  std::string file_;
  std::string why_;
  uint32_t entryCount_ = 0, clusterCount_ = 0, mainPage_ = 0xFFFFFFFF;
  uint64_t pathPtrPos_ = 0, clusterPtrPos_ = 0, mimeListPos_ = 0;
  std::vector<std::string> mimes_;
  // The title listing: where its u32 array starts in the file when its cluster
  // is not compressed, else it is read from the unpacked cluster.
  uint32_t listCount_ = 0;
  uint64_t listFilePos_ = 0;
  Entry listEntry_;

  uint8_t* cluster_ = nullptr;  // unpacked cluster, CLUSTER_MAX bytes
  size_t clusterSize_ = 0;
  uint32_t clusterNumber_ = 0xFFFFFFFF;
  bool clusterExtended_ = false;
  void* dctx_ = nullptr;

  bool readAt(uint64_t pos, void* buf, size_t len);
  bool listIndex(uint32_t position, uint32_t& index);
  bool loadCluster(uint32_t number, size_t needBytes);
  bool blobRange(const Entry& e, uint64_t& start, uint64_t& size, bool& inFile);
};

}  // namespace zim
