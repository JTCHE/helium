// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_group.h"

#include <utility>

#include "base/uuid.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"

DEFINE_USER_DATA(SpaceGroup);

SpaceGroup::SpaceGroup(BrowserWindowInterface& browser, std::string id)
    : id_(std::move(id)),
      scoped_unowned_user_data_(browser.GetUnownedUserDataHost(), *this) {}

SpaceGroup::~SpaceGroup() = default;

// static
const SpaceGroup* SpaceGroup::From(const BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

// static
std::string SpaceGroup::NewId() {
  return base::Uuid::GenerateRandomV4().AsLowercaseString();
}
