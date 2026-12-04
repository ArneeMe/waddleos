#pragma once
#include "core/activities/UiListActivity.h"

// Clock configuration under System settings: timezone, 12/24-hour format,
// home-header display, and "Hent tiden nå" (the time from arnee.me over the
// saved Wi-Fi, only when tapped). Only reachable when
// halClock.isAvailable() — SettingsActivity gates the entry.
class ClockSettingsActivity final : public UiListActivity {
 public:
  explicit ClockSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  static constexpr int ITEM_COUNT = 5;

  void onEnter() override;

 private:
  int listCount() const override { return ITEM_COUNT; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;

  // Row values are flash/translation strings assigned directly into rowItems_;
  // the one formatted value (the sync row's live time) lives here so its
  // pointer stays valid across the frame. Fits "HH:MM PM" + NUL.
  freeink::ui::ListItem rowItems_[ITEM_COUNT]{};
  char syncText_[48] = "";  // the sync row's value: the time now, or why it failed

  void syncClock();
};
