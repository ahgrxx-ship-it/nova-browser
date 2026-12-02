#pragma once

#include <optional>

namespace nort::atlas {
enum class PageCommand { Find, FindNext, FindPrevious, Print, Save, ZoomIn, ZoomOut, ZoomReset };

// Shell-owned tab commands. The CEF keyboard adapter forwards these so page
// content can never claim Ctrl+T/W/Tab/Shift+T before the shell resolves them.
enum class TabCommand { NewTab, CloseTab, NextTab, PreviousTab, ReopenClosed, SearchTabs };

constexpr std::optional<TabCommand> TabShortcut(int key, bool control,
                                                bool shift, bool alt) {
  if (!control || alt) return std::nullopt;
  if (key == 0x09)  // VK_TAB
    return shift ? TabCommand::PreviousTab : TabCommand::NextTab;
  if (shift) {
    if (key == 'T') return TabCommand::ReopenClosed;
    if (key == 'A') return TabCommand::SearchTabs;
    return std::nullopt;
  }
  switch (key) {
    case 'T': return TabCommand::NewTab;
    case 'W': return TabCommand::CloseTab;
    default: return std::nullopt;
  }
}

// Shared by the CEF keyboard adapter and future Eclipse controls.
constexpr std::optional<PageCommand> PageShortcut(int key, bool control,
                                                 bool shift, bool alt) {
  if (alt) return std::nullopt;
  if (control) {
    if (key == 0xbb || key == 0x6b) return PageCommand::ZoomIn;
    if (key == 0xbd || key == 0x6d) return PageCommand::ZoomOut;
    if (!shift && (key == '0' || key == 0x60)) return PageCommand::ZoomReset;
  }
  if (key == 0x72 && !control)  // F3
    return shift ? PageCommand::FindPrevious : PageCommand::FindNext;
  if (!control || shift) return std::nullopt;
  switch (key) {
    case 'F': return PageCommand::Find;
    case 'P': return PageCommand::Print;
    case 'S': return PageCommand::Save;
    default: return std::nullopt;
  }
}
}  // namespace nort::atlas
