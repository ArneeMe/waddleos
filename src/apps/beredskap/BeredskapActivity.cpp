#include "BeredskapActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>

#include <algorithm>

#include "BeredskapText.h"
#include "core/MappedInputManager.h"
#include "core/components/UITheme.h"
#include "core/fontIds.h"

namespace {
constexpr int SIDE = 20;
constexpr int ROW_H = 64;
constexpr int FOOTER = 60;
constexpr int BULLET = 22;
}  // namespace

BeredskapActivity::BeredskapActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Beredskap", renderer, mappedInput) {}

void BeredskapActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

int BeredskapActivity::pages() const {
  const int count = chapter < 0 ? beredskap::CHAPTER_COUNT : static_cast<int>(lines.size());
  return std::max(1, (count + perPage - 1) / perPage);
}

// The chapter's text in lines that fit the screen; "- " points hang indented.
void BeredskapActivity::layout() {
  lines.clear();
  const int width = renderer.getScreenWidth() - 2 * SIDE;
  std::string text = beredskap::CHAPTERS[chapter].text;
  size_t start = 0;
  while (start <= text.size()) {
    const size_t end = text.find('\n', start);
    std::string para = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (para.empty()) {
      lines.push_back({"", 0, false});
    } else {
      const bool point = para.compare(0, 2, "- ") == 0;
      if (point) para = para.substr(2);
      const auto wrapped = renderer.wrappedText(UI_12_FONT_ID, para.c_str(), width - (point ? BULLET : 0), 40);
      for (size_t i = 0; i < wrapped.size(); i++) {
        lines.push_back({(point && i == 0 ? "• " : "") + wrapped[i], point && i > 0 ? BULLET : 0, false});
      }
    }
    if (end == std::string::npos) break;
    start = end + 1;
  }
}

void BeredskapActivity::open(const int index) {
  chapter = index;
  page = 0;
  layout();
  requestUpdate();
}

void BeredskapActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back) || mappedInput.wasHomeGesture()) {
    if (chapter >= 0) {
      focus = chapter;
      chapter = -1;
      page = focus / perPage;
      requestUpdate();
    } else {
      activityManager.goHome();
    }
    return;
  }
  const bool next = mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::PageForward) ||
                    mappedInput.wasReleased(Button::Right);
  const bool prev = mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::PageBack) ||
                    mappedInput.wasReleased(Button::Left);
  if (chapter < 0) {
    if (next || prev) {
      focus = (focus + (next ? 1 : beredskap::CHAPTER_COUNT - 1)) % beredskap::CHAPTER_COUNT;
      page = focus / perPage;
      requestUpdate();
    } else if (mappedInput.wasReleased(Button::Confirm)) {
      open(focus);
      return;
    }
  } else if (next || prev) {
    page = std::max(0, std::min(pages() - 1, page + (next ? 1 : -1)));
    requestUpdate();
  }
  int x = 0, y = 0;
  if (!mappedInput.wasScreenTapped(x, y) || y < top) return;
  const int height = renderer.getScreenHeight();
  if (chapter >= 0 || y >= height - FOOTER) {
    // Pages: the right half forward, the left half back.
    page = std::max(0, std::min(pages() - 1, page + (x >= renderer.getScreenWidth() / 2 ? 1 : -1)));
    requestUpdate();
    return;
  }
  const int index = page * perPage + (y - top) / ROW_H;
  if (index < beredskap::CHAPTER_COUNT) open(index);
}

void BeredskapActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();
  renderer.clearScreen();
  const char* title = chapter < 0 ? "Beredskap" : beredskap::CHAPTERS[chapter].title;
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, title);
  top = metrics.topPadding + metrics.headerHeight + 10;

  if (chapter < 0) {
    perPage = std::max(1, (height - top - FOOTER) / ROW_H);
    int y = top;
    for (int i = page * perPage; i < beredskap::CHAPTER_COUNT && i < (page + 1) * perPage; i++) {
      if (i == focus) renderer.fillRect(0, y + 1, 6, ROW_H - 2);
      renderer.drawText(UI_12_FONT_ID, SIDE, y + 18, beredskap::CHAPTERS[i].title, true, EpdFontFamily::BOLD);
      y += ROW_H;
      renderer.drawLine(SIDE, y, width - SIDE, y);
    }
  } else {
    const int lineH = renderer.getLineHeight(UI_12_FONT_ID);
    perPage = std::max(1, (height - top - FOOTER) / lineH);
    int y = top + 6;
    for (int i = page * perPage; i < static_cast<int>(lines.size()) && i < (page + 1) * perPage; i++) {
      renderer.drawText(UI_12_FONT_ID, SIDE + lines[i].indent, y, lines[i].text.c_str());
      y += lineH;
    }
  }
  if (pages() > 1) {
    const std::string footer = "Side " + std::to_string(page + 1) + " av " + std::to_string(pages());
    renderer.drawCenteredText(SMALL_FONT_ID, height - FOOTER + 20, footer.c_str());
    if (page > 0) renderer.drawText(UI_12_FONT_ID, SIDE, height - FOOTER + 14, "<", true, EpdFontFamily::BOLD);
    if (page + 1 < pages()) {
      renderer.drawText(UI_12_FONT_ID, width - SIDE - 16, height - FOOTER + 14, ">", true, EpdFontFamily::BOLD);
    }
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
