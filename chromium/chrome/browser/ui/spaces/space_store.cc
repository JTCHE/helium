// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_store.h"

#include <algorithm>
#include <utility>

#include "base/no_destructor.h"
#include "base/uuid.h"
#include "base/values.h"
#include "chrome/browser/ui/spaces/space_group.h"
#include "components/prefs/pref_service.h"

namespace {

constexpr char kIdKey[] = "id";

std::string ReadString(const base::DictValue& entry, const char* key) {
  const std::string* const value = entry.FindString(key);
  return value ? *value : std::string();
}

}  // namespace

SpaceStore::Space::Space() = default;
SpaceStore::Space::Space(const Space&) = default;
SpaceStore::Space& SpaceStore::Space::operator=(const Space&) = default;
SpaceStore::Space::~Space() = default;
bool SpaceStore::Space::operator==(const Space&) const = default;

// static
SpaceStore& SpaceStore::Get(PrefService* local_state) {
  static base::NoDestructor<SpaceStore> store(local_state);
  return *store;
}

SpaceStore::SpaceStore(PrefService* local_state) : local_state_(local_state) {
  Load();
}

SpaceStore::~SpaceStore() = default;

const SpaceStore::Space* SpaceStore::Find(const std::string& id) const {
  const auto it = std::ranges::find(spaces_, id, &Space::id);
  return it == spaces_.end() ? nullptr : &*it;
}

SpaceStore::Space* SpaceStore::FindMutable(const std::string& id) {
  const auto it = std::ranges::find(spaces_, id, &Space::id);
  return it == spaces_.end() ? nullptr : &*it;
}

std::optional<size_t> SpaceStore::IndexOf(const std::string& id) const {
  const auto it = std::ranges::find(spaces_, id, &Space::id);
  if (it == spaces_.end()) {
    return std::nullopt;
  }
  return static_cast<size_t>(it - spaces_.begin());
}

std::string SpaceStore::Add(Space space, size_t index) {
  if (space.id.empty()) {
    space.id = NewId();
  }
  const std::string id = space.id;
  index = std::min(index, spaces_.size());
  spaces_.insert(spaces_.begin() + index, std::move(space));
  Changed();
  return id;
}

void SpaceStore::Remove(const std::string& id) {
  if (std::erase_if(spaces_, [&id](const Space& space) {
        return space.id == id;
      }) > 0) {
    Changed();
  }
}

void SpaceStore::Move(const std::string& id, size_t index) {
  const std::optional<size_t> from = IndexOf(id);
  if (!from) {
    return;
  }
  index = std::min(index, spaces_.size() - 1);
  if (*from == index) {
    return;
  }
  Space space = std::move(spaces_[*from]);
  spaces_.erase(spaces_.begin() + *from);
  spaces_.insert(spaces_.begin() + index, std::move(space));
  Changed();
}

void SpaceStore::SetName(const std::string& id, std::string name) {
  Space* const space = FindMutable(id);
  if (space && space->name != name) {
    space->name = std::move(name);
    Changed();
  }
}

void SpaceStore::SetColor(const std::string& id, std::string color) {
  Space* const space = FindMutable(id);
  if (space && space->color != color) {
    space->color = std::move(color);
    Changed();
  }
}

void SpaceStore::SetIcon(const std::string& id, std::string icon) {
  Space* const space = FindMutable(id);
  if (space && space->icon != icon) {
    space->icon = std::move(icon);
    Changed();
  }
}

void SpaceStore::SetProfile(const std::string& id, std::string profile) {
  Space* const space = FindMutable(id);
  if (space && space->profile != profile) {
    space->profile = std::move(profile);
    Changed();
  }
}

void SpaceStore::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}

void SpaceStore::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

// static
std::string SpaceStore::NewId() {
  return base::Uuid::GenerateRandomV4().AsLowercaseString();
}

void SpaceStore::Load() {
  bool gave_ids = false;
  for (const base::Value& entry :
       local_state_->GetList(SpaceGroup::kSpacesPref)) {
    if (!entry.is_dict()) {
      continue;
    }
    const base::DictValue& dict = entry.GetDict();
    Space space;
    space.id = ReadString(dict, kIdKey);
    space.name = ReadString(dict, SpaceGroup::kNameKey);
    space.color = ReadString(dict, SpaceGroup::kColorKey);
    space.icon = ReadString(dict, SpaceGroup::kIconKey);
    space.profile = ReadString(dict, SpaceGroup::kProfileKey);
    if (space.profile.empty()) {
      continue;
    }
    // A list saved before spaces had ids gets them once.
    if (space.id.empty() || Find(space.id)) {
      space.id = NewId();
      gave_ids = true;
    }
    spaces_.push_back(std::move(space));
  }
  if (gave_ids) {
    Changed();
  }
}

void SpaceStore::Changed() {
  base::ListValue list;
  for (const Space& space : spaces_) {
    base::DictValue entry;
    entry.Set(kIdKey, space.id);
    entry.Set(SpaceGroup::kNameKey, space.name);
    entry.Set(SpaceGroup::kColorKey, space.color);
    entry.Set(SpaceGroup::kIconKey, space.icon);
    entry.Set(SpaceGroup::kProfileKey, space.profile);
    list.Append(std::move(entry));
  }
  local_state_->SetList(SpaceGroup::kSpacesPref, std::move(list));
  // Written now, so that a crash right after keeps the change.
  local_state_->CommitPendingWrite();
  for (Observer& observer : observers_) {
    observer.OnSpacesChanged();
  }
}
