// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/app_wide_prefs.h"

#include <memory>
#include <optional>

#include "base/functional/bind.h"
#include "base/memory/raw_ptr.h"
#include "base/supports_user_data.h"
#include "base/values.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/spaces/space_group.h"
#include "components/prefs/pref_change_registrar.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"

namespace spaces {
namespace {

// The prefs of the window and the app. A name that a build does not register
// is skipped.
constexpr const char* kAppWidePrefNames[] = {
    "helium.browser.centered_location_bar",
    "helium.browser.custom_accelerators",
    "helium.browser.default_browser_infobar_rejected",
    "helium.browser.layout",
    "helium.browser.minimal_location_bar",
    "helium.browser.mru_tab_cycling",
    "helium.browser.native_frame_materials",
    "helium.browser.new_tab_next_to_active",
    "helium.browser.rounded_frame",
    "helium.browser.shift_right_click_context_menu",
    "helium.browser.show_avatar_button",
    "helium.browser.show_back_button",
    "helium.browser.show_dynamic_new_tab_button",
    "helium.browser.show_extensions_button",
    "helium.browser.show_media_button",
    "helium.browser.show_menu_button",
    "helium.browser.show_progress_bar",
    "helium.browser.show_reload_button",
    "helium.browser.show_vertical_tabs_collapse_button",
    "helium.browser.show_zoom_indicator",
    "helium.browser.ui_density",
    "helium.browser.vertical_right_aligned",
    "helium.browser.zen_mode",
    "helium.browser.zen_mode_sidebar_pinned",
    "helium.browser.zen_mode_top_chrome_pinned",
    "helium.settings.a11y.copy_page_url_shortcut",
    "helium.settings.behavior.vertical_collapse_shortcut",
    "browser.show_forward_button",
    "browser.show_home_button",
    "vertical_tabs.collapsed_state",
    "vertical_tabs.expand_on_hover",
    "vertical_tabs.uncollapsed_width",
};

constexpr char kWatcherKey[] = "helium_app_wide_prefs_watcher";

// Sets the pref `name` of `prefs` to `value`, or back to its default when
// `value` is empty, unless it has that value already or a policy sets it.
void Apply(PrefService* prefs,
           const char* name,
           const std::optional<base::Value>& value) {
  const PrefService::Preference* const preference = prefs->FindPreference(name);
  if (!preference || !preference->IsUserModifiable()) {
    return;
  }
  if (!value) {
    if (!preference->IsDefaultValue()) {
      prefs->ClearPref(name);
    }
    return;
  }
  if (*preference->GetValue() != *value) {
    prefs->Set(name, *value);
  }
}

// Copies the pref `name` of `source` to Local State and to the other loaded
// profiles.
void Share(Profile* source, const char* name) {
  const PrefService::Preference* const preference =
      source->GetPrefs()->FindPreference(name);
  std::optional<base::Value> value;
  if (!preference->IsDefaultValue()) {
    value = preference->GetValue()->Clone();
  }
  {
    ScopedDictPrefUpdate update(g_browser_process->local_state(),
                                SpaceGroup::kAppWidePrefsPref);
    if (value) {
      update->Set(name, value->Clone());
    } else {
      update->Remove(name);
    }
  }
  for (Profile* profile :
       g_browser_process->profile_manager()->GetLoadedProfiles()) {
    if (profile != source && !profile->IsOffTheRecord()) {
      Apply(profile->GetPrefs(), name, value);
    }
  }
}

// Shares each change of the app-wide prefs of a profile, for as long as the
// profile lives.
class Watcher : public base::SupportsUserData::Data {
 public:
  explicit Watcher(Profile* profile) : profile_(profile) {
    registrar_.Init(profile->GetPrefs());
    for (const char* name : kAppWidePrefNames) {
      if (profile->GetPrefs()->FindPreference(name)) {
        registrar_.Add(name, base::BindRepeating(&Share, profile_, name));
      }
    }
  }

 private:
  const raw_ptr<Profile> profile_;
  PrefChangeRegistrar registrar_;
};

}  // namespace

void WatchAppWidePrefs(Profile* profile) {
  if (profile->IsOffTheRecord() || profile->GetUserData(kWatcherKey)) {
    return;
  }
  const base::DictValue shared =
      g_browser_process->local_state()
          ->GetDict(SpaceGroup::kAppWidePrefsPref)
          .Clone();
  for (const char* name : kAppWidePrefNames) {
    const PrefService::Preference* const preference =
        profile->GetPrefs()->FindPreference(name);
    if (!preference) {
      continue;
    }
    if (const base::Value* const value = shared.Find(name)) {
      Apply(profile->GetPrefs(), name, value->Clone());
    } else if (!preference->IsDefaultValue()) {
      // The first profile to load with its own value gives it to the others.
      Share(profile, name);
    }
  }
  profile->SetUserData(kWatcherKey, std::make_unique<Watcher>(profile));
}

}  // namespace spaces
