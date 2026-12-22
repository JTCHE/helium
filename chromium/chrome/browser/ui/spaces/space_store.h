// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_SPACES_SPACE_STORE_H_
#define CHROME_BROWSER_UI_SPACES_SPACE_STORE_H_

#include <optional>
#include <string>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/observer_list.h"
#include "base/observer_list_types.h"
#include "chrome/browser/profiles/profile_attributes_storage_observer.h"

class PrefService;

// The spaces of the user, the one model every window shows. A window is a
// view of the spaces: it never owns them, and opening or closing a window
// leaves them as they are. Only the store reads and writes the Local State
// list of the spaces, and it writes it on every change. A space never outlives
// its profile: a deleted profile takes its spaces with it.
class SpaceStore : public ProfileAttributesStorageObserver {
 public:
  struct Space {
    Space();
    Space(const Space&);
    Space& operator=(const Space&);
    ~Space();

    bool operator==(const Space&) const;

    // Made once and kept: it ties the browsers of the space, in every window
    // and in the saved sessions, to the space.
    std::string id;
    // Empty for a space named by its place.
    std::string name;
    // A saved SpaceTheme color, or empty for the default.
    std::string color;
    // The name of a SpaceTheme icon, or empty for none.
    std::string icon;
    // The base name of the folder of the profile of the space.
    std::string profile;
  };

  class Observer : public base::CheckedObserver {
   public:
    // Any change: a space added, removed, moved or edited.
    virtual void OnSpacesChanged() = 0;
  };

  // The store of the browser process, which loads from `local_state` the first
  // time.
  static SpaceStore& Get(PrefService* local_state);

  explicit SpaceStore(PrefService* local_state);
  SpaceStore(const SpaceStore&) = delete;
  SpaceStore& operator=(const SpaceStore&) = delete;
  ~SpaceStore() override;

  const std::vector<Space>& spaces() const { return spaces_; }

  // The space with `id`, or null.
  const Space* Find(const std::string& id) const;
  // The place of the space with `id`, or nullopt.
  std::optional<size_t> IndexOf(const std::string& id) const;

  // Adds `space` at `index`, or at the end for an index past it. A space
  // without an id gets a new one. Returns the id.
  std::string Add(Space space, size_t index);
  void Remove(const std::string& id);
  void Move(const std::string& id, size_t index);
  void SetName(const std::string& id, std::string name);
  void SetColor(const std::string& id, std::string color);
  void SetIcon(const std::string& id, std::string icon);
  void SetProfile(const std::string& id, std::string profile);

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

  static std::string NewId();

  // ProfileAttributesStorageObserver:
  void OnProfileWillBeRemoved(const base::FilePath& profile_path) override;

 private:
  Space* FindMutable(const std::string& id);
  void Load();
  // Saves the list and tells the observers.
  void Changed();

  const raw_ptr<PrefService> local_state_;
  std::vector<Space> spaces_;
  base::ObserverList<Observer> observers_;
};

#endif  // CHROME_BROWSER_UI_SPACES_SPACE_STORE_H_
