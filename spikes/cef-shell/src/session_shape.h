#pragma once

#include <string>
#include <vector>

#include "tab_manager.h"

// Identity of the last session snapshot the shell handed to the worker.
//
// SaveSession runs on every title, loading and activation event. Before this, the
// shell built every CefListValue/CefDictionaryValue and wrote the whole JSON only
// to discover that `saved_session_` already held the same bytes. This keeps a
// compact copy of the persisted fields instead, captured only when a snapshot is
// known to be current (sent, or confirmed identical), so an unchanged event
// returns before serializing and a failed send is retried on the next one.
namespace nort::session {

struct ShapeTab {
  std::wstring address;
  std::wstring title;
  bool pinned = false;
  int group = 0;
};

struct ShapeGroup {
  int id = 0;
  std::wstring name;
  int color = 0;
  bool collapsed = false;
};

struct ShapeSeed {
  std::wstring address;
  std::wstring title;
  bool pinned = false;
  int group = 0;
};

struct ShapeWorkspace {
  std::wstring name;
  std::vector<ShapeSeed> tabs;
};

struct Shape {
  std::vector<ShapeTab> tabs;
  int active = 0;
  std::vector<ShapeGroup> groups;
  std::vector<ShapeWorkspace> workspaces;
};

// Active tab as the snapshot stores it.
inline int ShapeActive(const TabManager& manager) {
  const auto index = manager.IndexOf(manager.ActiveId());
  return index < 0 ? 0 : index;
}

// Compares the live state with the last captured shape without allocating. Raw
// values are compared, not the sanitized ones written to JSON: a difference that
// the writer would normalize away only costs one extra rebuild, never a missed
// save.
inline bool Matches(const Shape& shape, const TabManager& manager) {
  const auto& tabs = manager.Tabs();
  if (tabs.size() != shape.tabs.size()) return false;
  if (ShapeActive(manager) != shape.active) return false;
  for (std::size_t index = 0; index < tabs.size(); ++index) {
    const auto& tab = tabs[index];
    const auto& known = shape.tabs[index];
    if (tab.address != known.address || tab.title != known.title ||
        tab.pinned != known.pinned || tab.group != known.group) {
      return false;
    }
  }
  const auto& groups = manager.Groups();
  if (groups.size() != shape.groups.size()) return false;
  for (std::size_t index = 0; index < groups.size(); ++index) {
    const auto& group = groups[index];
    const auto& known = shape.groups[index];
    if (group.id != known.id || group.name != known.name ||
        group.color != known.color || group.collapsed != known.collapsed) {
      return false;
    }
  }
  const auto& workspaces = manager.Workspaces();
  if (workspaces.size() != shape.workspaces.size()) return false;
  for (std::size_t index = 0; index < workspaces.size(); ++index) {
    const auto& workspace = workspaces[index];
    const auto& known = shape.workspaces[index];
    if (workspace.name != known.name || workspace.tabs.size() != known.tabs.size())
      return false;
    for (std::size_t seed = 0; seed < workspace.tabs.size(); ++seed) {
      const auto& tab = workspace.tabs[seed];
      const auto& known_tab = known.tabs[seed];
      if (tab.address != known_tab.address || tab.title != known_tab.title ||
          tab.pinned != known_tab.pinned || tab.group != known_tab.group) {
        return false;
      }
    }
  }
  return true;
}

// Copies the persisted fields. Only called when the snapshot is current, so an
// unchanged event never pays for it.
inline Shape Capture(const TabManager& manager) {
  Shape shape;
  const auto& tabs = manager.Tabs();
  shape.tabs.reserve(tabs.size());
  for (const auto& tab : tabs) {
    shape.tabs.push_back(ShapeTab{tab.address, tab.title, tab.pinned, tab.group});
  }
  shape.active = ShapeActive(manager);
  const auto& groups = manager.Groups();
  shape.groups.reserve(groups.size());
  for (const auto& group : groups) {
    shape.groups.push_back(ShapeGroup{group.id, group.name, group.color, group.collapsed});
  }
  const auto& workspaces = manager.Workspaces();
  shape.workspaces.reserve(workspaces.size());
  for (const auto& workspace : workspaces) {
    ShapeWorkspace copy;
    copy.name = workspace.name;
    copy.tabs.reserve(workspace.tabs.size());
    for (const auto& seed : workspace.tabs) {
      copy.tabs.push_back(ShapeSeed{seed.address, seed.title, seed.pinned, seed.group});
    }
    shape.workspaces.push_back(std::move(copy));
  }
  return shape;
}

}  // namespace nort::session
