#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Zim.h"
#include "core/activities/Activity.h"

// Wikipedia (and any other Kiwix file): the .zim files in /Wiki on the SD card,
// read directly (Zim.h). "Søk" finds titles; an article reads in pages like a
// book chapter. "Oppdater" fetches the newest Norwegian Wikipedia from Kiwix
// over Wi-Fi (WikiUpdate.h), in pieces, when Arne asks.
class WikiActivity final : public Activity {
 public:
  WikiActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return downloading; }

  // For the screen previews (test/screens): what the keyboard would do.
  void searchForPreview(const std::string& text) { runSearch(text); }
  void openForPreview(const std::string& text) {
    runSearch(text);
    if (!hits.empty()) openArticle(hits[0]);
  }

 private:
  enum class View { Files, Search, Article, Update };
  struct Line {
    std::string text;
    int indent = 0;
    bool bold = false;
  };

  View view = View::Search;
  std::vector<std::string> files;  // /Wiki/*.zim
  std::unique_ptr<zim::Archive> archive;
  std::string fileName;
  std::string query;
  std::vector<zim::Entry> hits;
  std::string title;
  std::vector<Line> lines;
  std::string status;  // "Henter …" or why something failed
  int focus = 0;
  int page = 0;
  int perPage = 1;
  int top = 0;
  int searchY = 0, listY = 0;
  int updateY = 0, buttonY = 0;

  // Oppdater: the newest edition at Kiwix and how far its download has come.
  std::string latest;
  size_t held = 0, total = 0;
  bool downloading = false;

  bool openFile(const std::string& name);
  void ask();
  void runSearch(const std::string& text);
  void openArticle(const zim::Entry& e);
  void layout(const std::string& text);
  int pages() const;
  void checkForUpdate();
  void downloadStep();
  void stopDownload(const std::string& why);
};
