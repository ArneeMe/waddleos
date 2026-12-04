#include "NotesActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <Memory.h>

#include <algorithm>
#include <ctime>

#include "apps/messages/MeshUi.h"
#include "core/MappedInputManager.h"
#include "core/activities/util/KeyboardEntryActivity.h"
#include "core/fontIds.h"

namespace {
constexpr const char* DIR = "/Notater";
constexpr int SIDE = 20;
constexpr int ROW_H = 92;
constexpr size_t MAX_TITLE = 80;
constexpr size_t MAX_TEXT = 1000;

// "Handleliste\nmelk, brød" -> title and text.
void split(const std::string& note, std::string& title, std::string& text) {
  const size_t nl = note.find('\n');
  title = note.substr(0, nl);
  text = nl == std::string::npos ? std::string() : note.substr(nl + 1);
}

// "2026-10-27 14-32-05.txt" -> "27.10.2026 14:32".
std::string when(const std::string& file) {
  if (file.size() < 16) return file;
  return file.substr(8, 2) + "." + file.substr(5, 2) + "." + file.substr(0, 4) + " " + file.substr(11, 2) + ":" +
         file.substr(14, 2);
}
}  // namespace

// --- The list -------------------------------------------------------------------

NotesActivity::NotesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Notes", renderer, mappedInput) {}

void NotesActivity::reload() {
  Storage.mkdir(DIR);
  std::vector<std::string> names;
  for (const auto& f : Storage.listFiles(DIR, 200)) {
    const std::string name = f.c_str();
    if (name.size() > 4 && name.compare(name.size() - 4, 4, ".txt") == 0) names.push_back(name);
  }
  // Names are dates, so newest first is reverse order.
  std::sort(names.rbegin(), names.rend());
  std::vector<std::string> texts;
  for (const auto& n : names) {
    const String text = Storage.readFile((std::string(DIR) + "/" + n).c_str());
    texts.emplace_back(text.c_str());
  }
  RenderLock lock(*this);
  files = std::move(names);
  previews = std::move(texts);
  focus = std::min<int>(focus, static_cast<int>(files.size()));
}

void NotesActivity::onEnter() {
  Activity::onEnter();
  reload();
  requestUpdate();
}

// The title first; then the note opens with the keyboard for its text.
void NotesActivity::create() {
  auto keyboard =
      makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, "Tittel", "", MAX_TITLE, InputType::Text);
  if (!keyboard) return;
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (result.isCancelled) return;
    const std::string title = std::get<KeyboardResult>(result.data).text;
    if (title.empty()) return;
    const time_t now = time(nullptr);
    struct tm t {};
    localtime_r(&now, &t);
    char name[40];
    strftime(name, sizeof(name), "/Notater/%Y-%m-%d %H-%M-%S.txt", &t);
    Storage.writeFile(name, String(title.c_str()));
    activityManager.replaceActivity(std::make_unique<NoteActivity>(renderer, mappedInput, name, true));
  });
}

void NotesActivity::open(const int index) {
  activityManager.replaceActivity(
      std::make_unique<NoteActivity>(renderer, mappedInput, std::string(DIR) + "/" + files[index]));
}

void NotesActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back) || mappedInput.wasHomeGesture()) {
    activityManager.goHome();
    return;
  }
  const int count = static_cast<int>(files.size()) + 1;
  if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::PageForward)) {
    focus = (focus + 1) % count;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::PageBack)) {
    focus = (focus + count - 1) % count;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Confirm)) {
    if (focus == 0) {
      create();
    } else {
      open(focus - 1);
    }
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (newBox.contains(x, y)) {
      create();
      return;
    }
    for (size_t i = 0; i < rows.size(); i++) {
      if (rows[i].contains(x, y)) {
        open(static_cast<int>(i));
        return;
      }
    }
  }
}

void NotesActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  renderer.clearScreen();
  int y = meshui::drawTitle(renderer, "Notater");

  newBox = {SIDE, y, width - 2 * SIDE, 60};
  if (focus == 0) {
    renderer.fillRoundedRect(newBox.x, newBox.y, newBox.w, newBox.h, 14, Color::Black);
  } else {
    renderer.drawRoundedRect(newBox.x, newBox.y, newBox.w, newBox.h, 2, 14, true);
  }
  renderer.drawCenteredText(UI_12_FONT_ID, y + 16, "+ Nytt notat", focus != 0, EpdFontFamily::BOLD);
  y += 80;

  rows.assign(files.size(), Box{});
  for (size_t i = 0; i < files.size() && y + ROW_H < height; i++) {
    rows[i] = {0, y, width, ROW_H};
    if (static_cast<int>(i) + 1 == focus) renderer.fillRect(0, y + 1, 6, ROW_H - 2);
    std::string title, text;
    split(previews[i], title, text);
    std::replace(text.begin(), text.end(), '\n', ' ');
    renderer.drawText(UI_12_FONT_ID, SIDE, y + 8,
                      renderer.truncatedText(UI_12_FONT_ID, title.c_str(), width - 2 * SIDE, EpdFontFamily::BOLD).c_str(),
                      true, EpdFontFamily::BOLD);
    const std::string under = when(files[i]) + (text.empty() ? "" : "  ·  " + text);
    renderer.drawText(SMALL_FONT_ID, SIDE, y + 46,
                      renderer.truncatedText(SMALL_FONT_ID, under.c_str(), width - 2 * SIDE).c_str());
    y += ROW_H;
    renderer.drawLine(SIDE, y, width - SIDE, y);
  }
  if (files.empty()) renderer.drawCenteredText(UI_12_FONT_ID, y + 20, "Ingen notater ennå");
  renderer.displayBuffer();
}

// --- One note -------------------------------------------------------------------

NoteActivity::NoteActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path,
                           const bool editText)
    : Activity("Note", renderer, mappedInput), path(std::move(path)), editTextFirst(editText) {}

void NoteActivity::load() {
  const String note = Storage.readFile(path.c_str());
  split(note.c_str(), title, text);
}

void NoteActivity::save() { Storage.writeFile(path.c_str(), String((title + "\n" + text).c_str())); }

void NoteActivity::onEnter() {
  Activity::onEnter();
  load();
  requestUpdate();
  if (editTextFirst) {
    editTextFirst = false;
    press(TEXT);
  }
}

void NoteActivity::press(const int button) {
  if (button == DELETE) {
    if (!confirmDelete) {
      confirmDelete = true;
      requestUpdate();
      return;
    }
    Storage.remove(path.c_str());
    activityManager.replaceActivity(std::make_unique<NotesActivity>(renderer, mappedInput));
    return;
  }
  confirmDelete = false;
  const bool isTitle = button == TITLE;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, isTitle ? "Tittel" : title.c_str(),
                                                           isTitle ? title : text, isTitle ? MAX_TITLE : MAX_TEXT,
                                                           InputType::Text);
  if (!keyboard) return;
  startActivityForResult(std::move(keyboard), [this, isTitle](const ActivityResult& result) {
    if (result.isCancelled) return;
    const std::string typed = std::get<KeyboardResult>(result.data).text;
    if (isTitle && typed.empty()) return;  // a note keeps a title; "Slett" deletes it
    (isTitle ? title : text) = typed;
    save();
    requestUpdate();
  });
}

void NoteActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back) || mappedInput.wasHomeGesture()) {
    activityManager.replaceActivity(std::make_unique<NotesActivity>(renderer, mappedInput));
    return;
  }
  if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::PageForward)) {
    focus = (focus + 1) % BUTTONS;
    confirmDelete = false;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::PageBack)) {
    focus = (focus + BUTTONS - 1) % BUTTONS;
    confirmDelete = false;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Confirm)) {
    press(focus);
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y) && y >= buttonY) {
    press(std::min(BUTTONS - 1, x * BUTTONS / renderer.getScreenWidth()));
  }
}

void NoteActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  renderer.clearScreen();
  int y = meshui::drawTitle(renderer, "Notat");
  for (const auto& line : renderer.wrappedText(UI_12_FONT_ID, title.c_str(), width - 2 * SIDE, 3, EpdFontFamily::BOLD)) {
    renderer.drawText(UI_12_FONT_ID, SIDE, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += renderer.getLineHeight(UI_12_FONT_ID);
  }
  const size_t slash = path.rfind('/');
  renderer.drawText(SMALL_FONT_ID, SIDE, y + 4, when(path.substr(slash + 1)).c_str());
  y += 44;
  renderer.drawLine(SIDE, y, width - SIDE, y);
  y += 16;

  buttonY = height - 100;
  const int lineH = renderer.getLineHeight(UI_12_FONT_ID);
  if (text.empty()) {
    renderer.drawText(UI_12_FONT_ID, SIDE, y, "Ingen tekst ennå. Trykk «Tekst».");
  } else {
    // Each line of the note, wrapped, as many as fit above the buttons.
    size_t start = 0;
    while (start <= text.size() && y + lineH < buttonY - 10) {
      const size_t end = text.find('\n', start);
      const std::string para = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
      const int room = (buttonY - 10 - y) / lineH;
      if (para.empty()) {
        y += lineH;  // a blank line
      } else {
        for (const auto& line : renderer.wrappedText(UI_12_FONT_ID, para.c_str(), width - 2 * SIDE, room)) {
          renderer.drawText(UI_12_FONT_ID, SIDE, y, line.c_str());
          y += lineH;
        }
      }
      if (end == std::string::npos) break;
      start = end + 1;
    }
  }

  const char* labels[BUTTONS] = {"Tittel", "Tekst", confirmDelete ? "Slett?" : "Slett"};
  const int gap = 12;
  const int w = (width - 2 * SIDE - (BUTTONS - 1) * gap) / BUTTONS;
  for (int b = 0; b < BUTTONS; b++) {
    const int x = SIDE + b * (w + gap);
    const bool on = b == focus || (b == DELETE && confirmDelete);
    if (on) {
      renderer.fillRoundedRect(x, buttonY + 10, w, 64, 14, Color::Black);
    } else {
      renderer.drawRoundedRect(x, buttonY + 10, w, 64, 2, 14, true);
    }
    const int tw = renderer.getTextWidth(UI_12_FONT_ID, labels[b], EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, x + (w - tw) / 2, buttonY + 28, labels[b], !on, EpdFontFamily::BOLD);
  }
  renderer.displayBuffer();
}
