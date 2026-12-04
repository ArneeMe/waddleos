#pragma once

// The SD card as a directory on the computer (sim::rootDir).

#include <fcntl.h>
#include <unistd.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "SimArduino.h"

class HalFile {
 public:
  HalFile() = default;
  explicit HalFile(FILE* f) : f_(f) {}
  HalFile(HalFile&& o) noexcept : f_(o.f_) { o.f_ = nullptr; }
  HalFile& operator=(HalFile&& o) noexcept {
    close();
    f_ = o.f_;
    o.f_ = nullptr;
    return *this;
  }
  ~HalFile() { close(); }
  explicit operator bool() const { return f_ != nullptr; }
  int read(void* buf, size_t n) { return f_ ? int(std::fread(buf, 1, n, f_)) : -1; }
  int read() {
    if (!f_) return -1;
    const int c = std::fgetc(f_);
    return c == EOF ? -1 : c;
  }
  size_t write(const void* buf, size_t n) { return f_ ? std::fwrite(buf, 1, n, f_) : 0; }
  size_t fileSize() {
    if (!f_) return 0;
    const long at = std::ftell(f_);
    std::fseek(f_, 0, SEEK_END);
    const long size = std::ftell(f_);
    std::fseek(f_, at, SEEK_SET);
    return size_t(size);
  }
  bool seek(size_t pos) { return f_ && std::fseek(f_, long(pos), SEEK_SET) == 0; }
  bool seek64(uint64_t pos) { return f_ && fseeko(f_, off_t(pos), SEEK_SET) == 0; }
  bool seekCur(int64_t offset) { return f_ && std::fseek(f_, long(offset), SEEK_CUR) == 0; }
  bool truncate(uint64_t length) {
    return f_ && std::fflush(f_) == 0 && ftruncate(fileno(f_), off_t(length)) == 0;
  }
  bool close() {
    if (f_) std::fclose(f_);
    f_ = nullptr;
    return true;
  }

 private:
  FILE* f_ = nullptr;
};

class HalStorage {
 public:
  static std::string full(const char* path) { return sim::rootDir + path; }
  bool exists(const char* path) { return std::filesystem::exists(full(path)); }
  bool mkdir(const char* path, bool = true) { return std::filesystem::create_directories(full(path)) || exists(path); }
  bool remove(const char* path) { return std::filesystem::remove(full(path)); }
  bool removeDir(const char* path) { return std::filesystem::remove_all(full(path)) > 0; }
  bool replaceFile(const char* tmpPath, const char* path) {
    std::error_code ec;
    std::filesystem::rename(full(tmpPath), full(path), ec);
    return !ec;
  }
  // At most 50 000 bytes, as on the device (SDCardManager::readFile).
  String readFile(const char* path) {
    std::ifstream f(full(path), std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return String(ss.str().substr(0, 50000));
  }
  bool writeFile(const char* path, const String& content) {
    std::ofstream f(full(path), std::ios::binary | std::ios::trunc);
    f.write(content.c_str(), std::streamsize(content.length()));
    return bool(f);
  }
  std::vector<String> listFiles(const char* path = "/", int maxFiles = 200) {
    std::vector<String> names;
    std::error_code ec;
    // Files only, as on the device (SDCardManager skips folders).
    for (const auto& e : std::filesystem::directory_iterator(full(path), ec)) {
      if (int(names.size()) >= maxFiles) break;
      if (!e.is_directory()) names.emplace_back(e.path().filename().string().c_str());
    }
    return names;
  }
  std::vector<String> listDirs(const char* path, int maxDirs = 200) {
    std::vector<String> names;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(full(path), ec)) {
      if (int(names.size()) >= maxDirs) break;
      if (e.is_directory()) names.emplace_back(e.path().filename().string().c_str());
    }
    return names;
  }
  HalFile open(const char* path, int oflag = O_RDONLY) {
    const char* mode = "rb";
    if (oflag & O_APPEND) {
      mode = "ab";
    } else if (oflag & O_TRUNC) {
      mode = "wb";
    } else if (oflag & (O_WRONLY | O_RDWR)) {
      mode = "r+b";
    }
    return HalFile(std::fopen(full(path).c_str(), mode));
  }
};

inline HalStorage Storage;
