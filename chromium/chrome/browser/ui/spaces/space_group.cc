// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_group.h"

#include <utility>

#include "base/uuid.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "components/prefs/pref_registry_simple.h"

DEFINE_USER_DATA(SpaceGroup);

SpaceGroup::SpaceGroup(BrowserWindowInterface& browser,
                       std::string id,
                       int order)
    : id_(std::move(id)),
      order_(order),
      scoped_unowned_user_data_(browser.GetUnownedUserDataHost(), *this) {}

SpaceGroup::~SpaceGroup() = default;

// static
const SpaceGroup* SpaceGroup::From(const BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

// static
SpaceGroup* SpaceGroup::From(BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

// static
void SpaceGroup::RegisterLocalStatePrefs(PrefRegistrySimple* registry) {
  registry->RegisterListPref(kSpacesPref);
  registry->RegisterDictionaryPref(kAppWidePrefsPref);
}

// static
std::string SpaceGroup::NewId() {
  return base::Uuid::GenerateRandomV4().AsLowercaseString();
}
