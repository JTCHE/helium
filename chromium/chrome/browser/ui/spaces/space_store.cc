// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_store.h"

#include <algorithm>
#include <utility>

#include "base/no_destructor.h"
#include "base/uuid.h"
#include "base/values.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/spaces/space_group.h"
#include "components/prefs/pref_service.h"

namespace {

constexpr char kIdKey[] = "id";

std::string ReadString(const base::DictValue& entry, const char* key) {
  const std::string* const value = entry.FindString(key);
  return value ? *value : std::string();
}

// The profiles the user has, or null in a process without a profile manager.
ProfileAttributesStorage* GetProfileStorage() {
  ProfileManager* const profile_manager =
      g_browser_process ? g_browser_process->profile_manager() : nullptr;
  return profile_manager ? &profile_manager->GetProfileAttributesStorage()
                         : nullptr;
}

// Whether the profile with folder `base_name` still exists. Without a profile
// manager, every profile counts as existing.
bool ProfileExists(const std::string& base_name) {
  ProfileAttributesStorage* const storage = GetProfileStorage();
  if (!storage) {
    return true;
  }
  const base::FilePath path =
      g_browser_process->profile_manager()->user_data_dir().Append(
          base::FilePath::FromUTF8Unsafe(base_name));
  return storage->GetProfileAttributesWithPath(path) != nullptr;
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
  // The store lives as long as the process, past the storage, so it never
  // stops observing.
  if (ProfileAttributesStorage* const storage = GetProfileStorage()) {
    storage->AddObserver(this);
  }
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

void SpaceStore::OnProfileWillBeRemoved(const base::FilePath& profile_path) {
  const std::string base_name = profile_path.BaseName().AsUTF8Unsafe();
  const size_t count = std::ranges::count(spaces_, base_name, &Space::profile);
  if (count == 0) {
    return;
  }
  if (count == spaces_.size()) {
    // The last space stays: it moves to a profile that is left, if any.
    std::string other_profile;
    for (const ProfileAttributesEntry* const entry :
         GetProfileStorage()->GetAllProfilesAttributes()) {
      if (entry->GetPath() != profile_path) {
        other_profile = entry->GetPath().BaseName().AsUTF8Unsafe();
        break;
      }
    }
    if (!other_profile.empty()) {
      Space kept = std::move(spaces_.back());
      kept.profile = std::move(other_profile);
      spaces_.clear();
      spaces_.push_back(std::move(kept));
      Changed();
      return;
    }
  }
  std::erase_if(spaces_, [&base_name](const Space& space) {
    return space.profile == base_name;
  });
  Changed();
}

// static
std::string SpaceStore::NewId() {
  return base::Uuid::GenerateRandomV4().AsLowercaseString();
}

void SpaceStore::Load() {
  bool gave_ids = false;
  bool dropped = false;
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
    // A space whose profile was deleted goes with it.
    if (space.profile.empty() || !ProfileExists(space.profile)) {
      dropped = true;
      continue;
    }
    // A list saved before spaces had ids gets them once.
    if (space.id.empty() || Find(space.id)) {
      space.id = NewId();
      gave_ids = true;
    }
    spaces_.push_back(std::move(space));
  }
  if (gave_ids || dropped) {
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
