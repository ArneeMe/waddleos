#include "ClockSettingsActivity.h"

#include <GfxRenderer.h>
#include <HalClock.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "core/WaddleSettings.h"
#include "core/MappedInputManager.h"
#include "TimezonePickerActivity.h"
#include "apps/store/AppNet.h"
#include "core/components/UITheme.h"
#include "core/util/Timezones.h"

namespace fui = freeink::ui;

namespace {
enum MenuItem {
  ITEM_TIMEZONE = 0,
  ITEM_DST,
  ITEM_FORMAT,
  ITEM_SHOW_ON_HOME,
  ITEM_SYNC,
};

constexpr const char* TIME_URL = "https://arnee.me/api/tid";

const StrId menuNames[ClockSettingsActivity::ITEM_COUNT] = {
    StrId::STR_TIMEZONE,        StrId::STR_CLOCK_DST,      StrId::STR_CLOCK_FORMAT,
    StrId::STR_CLOCK_IN_HEADER, StrId::STR_CLOCK_IN_HEADER,  // the last label is set in onEnter
};

const StrId dstNames[WaddleSettings::CLOCK_DST_MODE_COUNT] = {StrId::STR_CLOCK_DST_AUTO, StrId::STR_STATE_ON,
                                                                  StrId::STR_STATE_OFF};
}  // namespace

ClockSettingsActivity::ClockSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("ClockSettings", renderer, mappedInput) {}

void ClockSettingsActivity::onEnter() {
  UiListActivity::onEnter();
  for (int i = 0; i < ITEM_COUNT; i++) {
    rowItems_[i].label = I18N.get(menuNames[i]);
    rowItems_[i].actionValue = static_cast<int16_t>(i);
  }
  rowItems_[ITEM_SYNC].label = "Hent tiden nå";
}

const char* ClockSettingsActivity::headerTitle() const { return tr(STR_CLOCK); }

void ClockSettingsActivity::activateIndex(const int index) {
  nav.selected = index;
  app.clearTapFlash();
  switch (index) {
    case ITEM_TIMEZONE:
      if (auto activity = makeUniqueNoThrow<TimezonePickerActivity>(renderer, mappedInput)) {
        startActivityForResult(std::move(activity), nullptr);
      } else {
        LOG_ERR("CLKSET", "OOM: TimezonePickerActivity");
      }
      return;
    case ITEM_DST:
      SETTINGS.clockDst = (SETTINGS.clockDst + 1) % WaddleSettings::CLOCK_DST_MODE_COUNT;
      timezones::applyToClock();
      break;
    case ITEM_FORMAT:
      SETTINGS.clockFormat = (SETTINGS.clockFormat + 1) % 2;
      break;
    case ITEM_SHOW_ON_HOME:
      SETTINGS.clockShowInHeader = (SETTINGS.clockShowInHeader + 1) % 2;
      break;
    case ITEM_SYNC:
      syncClock();
      return;
    default:
      return;
  }
  SETTINGS.saveToFile();
  requestUpdate();
}

// Joins the saved Wi-Fi, asks arnee.me for the time and turns Wi-Fi off again.
void ClockSettingsActivity::syncClock() {
  snprintf(syncText_, sizeof(syncText_), "Henter ...");
  requestUpdateAndWait();
  std::string body, err;
  const bool ok = apps::net::get(TIME_URL, body, 32, err);
  apps::net::off();
  const long long epoch = ok ? atoll(body.c_str()) : 0;
  // Anything before 2025 is not a real answer.
  if (epoch > 1735689600LL && halClock.setUtc(static_cast<time_t>(epoch))) {
    struct tm local {};
    if (halClock.localTime(local)) {
      snprintf(syncText_, sizeof(syncText_), "Satt til %02d:%02d %02d.%02d.%d", local.tm_hour, local.tm_min,
               local.tm_mday, local.tm_mon + 1, local.tm_year + 1900);
    }
  } else {
    snprintf(syncText_, sizeof(syncText_), "%s", ok ? "Fikk et rart svar" : err.c_str());
  }
  requestUpdate();
}

void ClockSettingsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  // Every value is a flash/translation string or the member time buffer, so
  // the render pass allocates nothing.
  rowItems_[ITEM_TIMEZONE].value = timezones::table()[timezones::activeIndex()].name;
  const uint8_t dst = SETTINGS.clockDst < WaddleSettings::CLOCK_DST_MODE_COUNT ? SETTINGS.clockDst : uint8_t{0};
  rowItems_[ITEM_DST].value = I18N.get(dstNames[dst]);
  rowItems_[ITEM_FORMAT].value = SETTINGS.clockFormat == 1 ? tr(STR_CLOCK_FORMAT_12H) : tr(STR_CLOCK_FORMAT_24H);
  GUI.setCheckboxRow(rowItems_[ITEM_SHOW_ON_HOME], SETTINGS.clockShowInHeader);
  rowItems_[ITEM_SYNC].value = syncText_[0] ? syncText_ : "over Wi-Fi";

  fui::ListProps props;
  props.items = rowItems_;
  props.count = ITEM_COUNT;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 2;
  syncListViewport(screen, props);
  screen.list(props);
}
