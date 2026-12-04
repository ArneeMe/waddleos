#include "WikiActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <Memory.h>

#include <algorithm>

#include "HtmlText.h"
#include "core/MappedInputManager.h"
#include "core/activities/util/KeyboardEntryActivity.h"
#include "core/components/UITheme.h"
#include "core/fontIds.h"

namespace {
constexpr const char* DIR = "/Wiki";
constexpr int SIDE = 20;
constexpr int ROW_H = 64;
constexpr int SEARCH_H = 60;
constexpr int FOOTER = 60;
constexpr int BULLET = 22;
constexpr size_t MAX_HITS = 40;
constexpr size_t MAX_ARTICLE = 2 * 1024 * 1024;

std::string thousands(const uint32_t n) {
  std::string s = std::to_string(n);
  for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), " ");
  return s;
}
}  // namespace

WikiActivity::WikiActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Wiki", renderer, mappedInput) {}

void WikiActivity::onEnter() {
  Activity::onEnter();
  files.clear();
  Storage.mkdir(DIR);
  for (const auto& f : Storage.listFiles(DIR, 50)) {
    const std::string name = f.c_str();
    if (name.size() > 4 && name.compare(name.size() - 4, 4, ".zim") == 0) files.push_back(name);
  }
  std::sort(files.begin(), files.end());
  if (files.size() == 1) {
    openFile(files[0]);
  } else {
    view = View::Files;
  }
  requestUpdate();
}

void WikiActivity::onExit() {
  archive.reset();
  Activity::onExit();
}

bool WikiActivity::openFile(const std::string& name) {
  archive.reset(new (std::nothrow) zim::Archive());
  if (!archive || !archive->open(std::string(DIR) + "/" + name)) {
    status = archive ? "Kan ikke åpne " + name + ": " + archive->why() : "For lite minne";
    archive.reset();
    view = View::Files;
    return false;
  }
  fileName = name;
  view = View::Search;
  hits.clear();
  query.clear();
  status.clear();
  focus = 0;
  return true;
}

void WikiActivity::ask() {
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, "Søk i Wikipedia", query, 80,
                                                           InputType::Text);
  if (!keyboard) return;
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (result.isCancelled) return;
    runSearch(std::get<KeyboardResult>(result.data).text);
  });
}

void WikiActivity::runSearch(const std::string& text) {
  query = text;
  status = "Søker …";
  requestUpdateAndWait();
  hits = archive->search(query, MAX_HITS);
  status = hits.empty() ? "Fant ingen titler som begynner med «" + query + "»" : "";
  focus = 0;
  page = 0;
  requestUpdate();
}

void WikiActivity::openArticle(const zim::Entry& e) {
  status = "Henter " + e.title + " …";
  requestUpdateAndWait();
  std::string html;
  if (!archive->content(e, html, MAX_ARTICLE)) {
    status = "Fikk ikke lest artikkelen: " + archive->why();
    requestUpdate();
    return;
  }
  title = e.title;
  layout(wiki::htmlToText(html));
  status.clear();
  view = View::Article;
  page = 0;
  requestUpdate();
}

// The article in lines that fit the screen: "# " headings bold, "- " points indented.
void WikiActivity::layout(const std::string& text) {
  lines.clear();
  const int width = renderer.getScreenWidth() - 2 * SIDE;
  size_t start = 0;
  while (start <= text.size()) {
    const size_t end = text.find('\n', start);
    std::string para = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (para.empty()) {
      lines.push_back({"", 0, false});
    } else {
      const bool head = para.compare(0, 2, "# ") == 0;
      const bool point = para.compare(0, 2, "- ") == 0;
      if (head || point) para = para.substr(2);
      const auto style = head ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
      const auto wrapped = renderer.wrappedText(UI_12_FONT_ID, para.c_str(), width - (point ? BULLET : 0), 200, style);
      for (size_t i = 0; i < wrapped.size(); i++) {
        lines.push_back({(point && i == 0 ? "• " : "") + wrapped[i], point && i > 0 ? BULLET : 0, head});
      }
    }
    if (end == std::string::npos) break;
    start = end + 1;
  }
}

int WikiActivity::pages() const {
  const int count = view == View::Article ? static_cast<int>(lines.size()) : static_cast<int>(hits.size());
  return std::max(1, (count + perPage - 1) / perPage);
}

void WikiActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back) || mappedInput.wasHomeGesture()) {
    if (view == View::Article) {
      view = View::Search;
      page = focus / std::max(1, perPage);
      requestUpdate();
    } else if (view == View::Search && files.size() > 1) {
      archive.reset();
      view = View::Files;
      focus = 0;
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
  const bool ok = mappedInput.wasReleased(Button::Confirm);
  int x = 0, y = 0;
  const bool tapped = mappedInput.wasScreenTapped(x, y);
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();

  if (view == View::Files) {
    const int count = static_cast<int>(files.size());
    if (count == 0) return;
    if (next || prev) {
      focus = (focus + (next ? 1 : count - 1)) % count;
      requestUpdate();
    } else if (ok) {
      openFile(files[focus]);
      requestUpdate();
    } else if (tapped && y >= listY) {
      const int i = (y - listY) / ROW_H;
      if (i < count && openFile(files[i])) requestUpdate();
    }
    return;
  }
  if (view == View::Article) {
    if (next || prev || (tapped && y >= top)) {
      const bool forward = next || (tapped && x >= width / 2);
      page = std::max(0, std::min(pages() - 1, page + (forward ? 1 : -1)));
      requestUpdate();
    }
    return;
  }
  // Search: the box, then the hits (focus 0 is the box).
  const int count = static_cast<int>(hits.size()) + 1;
  if (next || prev) {
    focus = (focus + (next ? 1 : count - 1)) % count;
    page = focus > 0 ? (focus - 1) / perPage : 0;
    requestUpdate();
  } else if (ok) {
    if (focus == 0) {
      ask();
    } else {
      openArticle(hits[focus - 1]);
    }
  } else if (tapped) {
    if (y >= searchY && y < searchY + SEARCH_H) {
      ask();
    } else if (y >= height - FOOTER && pages() > 1) {
      page = std::max(0, std::min(pages() - 1, page + (x >= width / 2 ? 1 : -1)));
      requestUpdate();
    } else if (y >= listY) {
      const size_t i = size_t(page * perPage + (y - listY) / ROW_H);
      if (i < hits.size()) {
        focus = int(i) + 1;
        openArticle(hits[i]);
      }
    }
  }
}

void WikiActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();
  renderer.clearScreen();
  const std::string header = view == View::Article ? title : "Wikipedia";
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, header.c_str());
  top = metrics.topPadding + metrics.headerHeight + 10;
  int y = top;

  if (view == View::Files) {
    if (files.empty()) {
      const char* help =
          "Ingen Wikipedia på minnekortet ennå.\n\nLast ned wikipedia_nb_all_nopic fra download.kiwix.org/zim/wikipedia "
          "(norsk bokmål uten bilder) og legg filen i mappen Wiki på minnekortet, med en kortleser.\n\nAndre filer fra "
          "Kiwix virker også.";
      std::string text = help;
      size_t start = 0;
      while (start <= text.size()) {
        const size_t end = text.find('\n', start);
        const std::string para = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        for (const auto& line : renderer.wrappedText(UI_12_FONT_ID, para.empty() ? " " : para.c_str(), width - 2 * SIDE, 10)) {
          renderer.drawText(UI_12_FONT_ID, SIDE, y, line.c_str());
          y += renderer.getLineHeight(UI_12_FONT_ID);
        }
        if (para.empty()) y += renderer.getLineHeight(UI_12_FONT_ID) / 2;
        if (end == std::string::npos) break;
        start = end + 1;
      }
    } else {
      if (!status.empty()) {
        renderer.drawText(SMALL_FONT_ID, SIDE, y, status.c_str());
        y += 36;
      }
      listY = y;
      for (size_t i = 0; i < files.size() && y + ROW_H < height; i++) {
        if (int(i) == focus) renderer.fillRect(0, y + 1, 6, ROW_H - 2);
        renderer.drawText(UI_12_FONT_ID, SIDE, y + 18,
                          renderer.truncatedText(UI_12_FONT_ID, files[i].c_str(), width - 2 * SIDE).c_str(), true,
                          EpdFontFamily::BOLD);
        y += ROW_H;
        renderer.drawLine(SIDE, y, width - SIDE, y);
      }
    }
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  if (view == View::Article) {
    const int lineH = renderer.getLineHeight(UI_12_FONT_ID);
    perPage = std::max(1, (height - top - FOOTER) / lineH);
    y += 6;
    for (int i = page * perPage; i < static_cast<int>(lines.size()) && i < (page + 1) * perPage; i++) {
      renderer.drawText(UI_12_FONT_ID, SIDE + lines[i].indent, y, lines[i].text.c_str(), true,
                        lines[i].bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
      y += lineH;
    }
  } else {
    // The search box, how big the file is, then the hits.
    searchY = y;
    renderer.drawRoundedRect(SIDE, y, width - 2 * SIDE, SEARCH_H - 10, focus == 0 ? 3 : 1, 10, true);
    const std::string box = query.empty() ? "Søk etter en tittel" : "Søk: " + query;
    renderer.drawText(UI_12_FONT_ID, SIDE + 16, y + 12, box.c_str(), true,
                      query.empty() ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD);
    y += SEARCH_H;
    const std::string line =
        status.empty() ? fileName + " · " + thousands(archive ? archive->articleCount() : 0) + " titler" : status;
    renderer.drawText(SMALL_FONT_ID, SIDE, y, renderer.truncatedText(SMALL_FONT_ID, line.c_str(), width - 2 * SIDE).c_str());
    y += 40;
    listY = y;
    perPage = std::max(1, (height - listY - FOOTER) / ROW_H);
    for (int i = page * perPage; i < static_cast<int>(hits.size()) && i < (page + 1) * perPage; i++) {
      if (i + 1 == focus) renderer.fillRect(0, y + 1, 6, ROW_H - 2);
      renderer.drawText(UI_12_FONT_ID, SIDE, y + 18,
                        renderer.truncatedText(UI_12_FONT_ID, hits[i].title.c_str(), width - 2 * SIDE).c_str());
      y += ROW_H;
      renderer.drawLine(SIDE, y, width - SIDE, y);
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
