// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_SPACES_SPACE_GROUP_H_
#define CHROME_BROWSER_UI_SPACES_SPACE_GROUP_H_

#include <string>
#include <utility>

#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;
class PrefRegistrySimple;

// The browsers that share one window as spaces share a group. The id of the
// group is saved with the session of each of them, so that the restored
// browsers share a window again, even when their profiles differ.
class SpaceGroup {
 public:
  DECLARE_USER_DATA(SpaceGroup);

  // The key of the group id in the extra data of a saved window.
  static constexpr char kSessionKey[] = "space_group";

  // The key of the place of a space in its window, in the extra data of a
  // saved window.
  static constexpr char kOrderSessionKey[] = "space_order";

  // The key of the id of the space (see SpaceStore) a saved browser shows, in
  // the extra data of a saved window.
  static constexpr char kSpaceIdSessionKey[] = "space_id";

  // The Local State list of the spaces the user made, in their order. Each is
  // a dictionary with the base name of its profile, its name, its color and
  // its icon.
  static constexpr char kSpacesPref[] = "helium.spaces";
  static constexpr char kProfileKey[] = "profile";
  static constexpr char kNameKey[] = "name";
  static constexpr char kColorKey[] = "color";
  static constexpr char kIconKey[] = "icon";

  // The Local State dictionary of the prefs that every profile shares, by
  // pref name. See spaces::WatchAppWidePrefs().
  static constexpr char kAppWidePrefsPref[] = "helium.app_wide_prefs";

  static void RegisterLocalStatePrefs(PrefRegistrySimple* registry);

  SpaceGroup(BrowserWindowInterface& browser, std::string id, int order = -1);
  SpaceGroup(const SpaceGroup&) = delete;
  SpaceGroup& operator=(const SpaceGroup&) = delete;
  ~SpaceGroup();

  static const SpaceGroup* From(const BrowserWindowInterface* browser);
  static SpaceGroup* From(BrowserWindowInterface* browser);

  // A new id, for a window that has no group yet.
  static std::string NewId();

  const std::string& id() const { return id_; }

  // The place of the space among the spaces of its window, as the user last
  // ordered them, or -1 if the user never did. A space without one goes after
  // the others.
  int order() const { return order_; }
  void set_order(int order) { order_ = order; }

  // The id of the space of the SpaceStore this browser shows, or empty while
  // it has none yet.
  const std::string& space_id() const { return space_id_; }
  void set_space_id(std::string space_id) { space_id_ = std::move(space_id); }

 private:
  const std::string id_;
  int order_ = -1;
  std::string space_id_;
  ui::ScopedUnownedUserData<SpaceGroup> scoped_unowned_user_data_;
};

// Makes `space` show the space with `space_id`, as for a browser that a
// session restore brings into an existing one. Defined with the views of the
// window.
void SetRestoredSpaceId(BrowserWindowInterface* space,
                        const std::string& space_id);

#endif  // CHROME_BROWSER_UI_SPACES_SPACE_GROUP_H_
