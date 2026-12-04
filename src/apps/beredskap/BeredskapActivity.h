#pragma once

#include <string>
#include <vector>

#include "core/activities/Activity.h"

// Beredskap: the built-in emergency handbook (BeredskapText.h). The chapters
// first; a chapter reads in pages: tap the right half or press down for the
// next page, the left half or up for the one before. Back goes to the chapters.
class BeredskapActivity final : public Activity {
 public:
  BeredskapActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct Line {
    std::string text;
    int indent = 0;
    bool bold = false;
  };
  int chapter = -1;  // -1 = the list of chapters
  int page = 0;
  int focus = 0;
  int top = 0;
  int perPage = 1;
  std::vector<Line> lines;  // the open chapter, wrapped

  int pages() const;
  void open(int index);
  void layout();
};
