#pragma once

#include <string>
#include <vector>

#include "core/activities/Activity.h"

// Notater: personal notes in /Notater on the SD card, one text file each. The
// first line is the title and the rest the text, so older one-line notes still
// read as a title. "+ Nytt notat" asks for the title, then the text.
class NotesActivity final : public Activity {
 public:
  NotesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct Box {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
  };
  std::vector<std::string> files;  // newest first
  std::vector<std::string> previews;
  std::vector<Box> rows;
  Box newBox;
  int focus = 0;  // 0 = "Nytt notat", 1.. = notes

  void reload();
  void create();
  void open(int index);
};

// One note: its title, when it was made, and the whole text. Buttons change
// the title or the text, or delete it (tap twice).
class NoteActivity final : public Activity {
 public:
  // editText: open the keyboard for the text at once (a new note).
  NoteActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path, bool editText = false);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum Button { TITLE, TEXT, DELETE, BUTTONS };
  std::string path;
  std::string title, text;
  bool editTextFirst;
  bool confirmDelete = false;
  int buttonY = 0;
  int focus = TEXT;

  void load();
  void save();
  void press(int button);
};
