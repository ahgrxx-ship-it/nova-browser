#pragma once

#include <optional>

namespace nort::atlas {
enum class PageCommand { Find, FindNext, FindPrevious, Print, Save };

// Shared by the CEF keyboard adapter and future Eclipse controls.
constexpr std::optional<PageCommand> PageShortcut(int key, bool control,
                                                 bool shift, bool alt) {
  if (alt) return std::nullopt;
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
