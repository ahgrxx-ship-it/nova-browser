#pragma once

#include <windows.h>

#include <optional>
#include <string>
#include <vector>

// M0071 · GENESIS · link interaction model.
//
// The shell owns two related decisions that Chromium only *asks* about:
//   * how a click on a link maps to a destination (current tab, background
//     tab, foreground tab), and
//   * what a right click on a link offers.
//
// Everything here is a pure function so it can be tested without CEF, without
// a message loop and without a browser. The CEF adapter only supplies facts
// (link URL, modifiers, what the page already decided) and executes the
// resulting command with the command authority that already exists.

namespace nort::links {

enum class Action {
  Ignore,          // the shell has nothing to add; leave it to Chromium
  OpenBackground,  // new tab, not activated
  OpenForeground,  // new tab, activated
};

// Where a link lives, as reported by the renderer for a real anchor.
struct ClickContext {
  bool is_link = false;
  // Chromium's decision after the page's own handlers ran. A page that already
  // opens the link itself (target=_blank, window.open, preventDefault + open)
  // reports `page_handled`; intercepting it again would open two tabs.
  bool page_handled = false;
  bool control = false;
  bool shift = false;
  bool alt = false;
};

// Conventional desktop mapping, applied only when the page did not already
// decide. Ctrl = background tab, Ctrl+Shift = foreground tab, Shift = new
// window (a separate top-level tab until multiwindow lands). Alt is reserved
// for downloads by the platform and is never turned into a tab.
inline Action ResolveClick(const ClickContext& click) {
  if (!click.is_link || click.page_handled) return Action::Ignore;
  if (click.alt) return Action::Ignore;
  if (click.control) return click.shift ? Action::OpenForeground : Action::OpenBackground;
  if (click.shift) return Action::OpenForeground;
  return Action::Ignore;
}

// Link destinations the shell may act on. Mirrors the navigation policy: HTTP
// and HTTPS only, no credentials, no internal placeholder host. Anything else
// (javascript:, file:, data:, mailto:, chrome:) stays with Chromium, which can
// still show it or hand it to the OS.
struct Destination {
  std::string scheme;
  std::string host;
  std::string username;
  std::string password;
  std::string spec;
};

inline bool IsActionableLink(const Destination& link) {
  if (link.spec.empty() || link.host.empty()) return false;
  if (!link.username.empty() || !link.password.empty()) return false;
  if (link.host == "nort.invalid") return false;
  return link.scheme == "http" || link.scheme == "https";
}

enum class LinkCommand {
  Open,
  OpenBackground,
  OpenForeground,
  CopyAddress,
  SaveLink,
  OpenImage,
  CopyImageAddress,
  SaveImage,
  CopySelection,
  CopyPageAddress,
};

// One menu row. `enabled` lets the caller grey a command whose backend is not
// available in the current runtime (for example Save in Alloy), instead of
// offering an action that would silently do nothing.
struct LinkMenuRow {
  enum class Kind { Command, Separator, Section };
  Kind kind = Kind::Command;
  int id = 0;
  const wchar_t* english = L"";
  const wchar_t* spanish = L"";
  LinkCommand command = LinkCommand::Open;
  bool enabled = true;
};

struct LinkMenuInput {
  bool has_link = false;
  bool link_actionable = false;   // HTTP(S) and safe to re-open ourselves
  bool has_selection = false;
  bool has_image = false;
  bool can_copy_page = true;
  bool can_save = false;          // backend available in this runtime
};

// Stable command identifiers so the adapter never has to reason about row
// positions. They are deliberately far from the tab menu's 1..11 range.
constexpr int kIdOpen = 100;
constexpr int kIdOpenBackground = 101;
constexpr int kIdOpenForeground = 102;
constexpr int kIdCopyLink = 103;
constexpr int kIdSaveLink = 104;
constexpr int kIdOpenImage = 110;
constexpr int kIdCopyImage = 111;
constexpr int kIdSaveImage = 112;
constexpr int kIdCopySelection = 120;
constexpr int kIdCopyPage = 121;

// The rows a link context menu shows for the given facts, in order. Returns an
// empty list when there is nothing the shell can honestly offer, so the caller
// can fall back to Chromium's own menu.
inline std::vector<LinkMenuRow> BuildLinkMenu(const LinkMenuInput& in) {
  std::vector<LinkMenuRow> rows;
  const auto command = [&rows](int id, const wchar_t* en, const wchar_t* es,
                               LinkCommand cmd, bool enabled) {
    rows.push_back({LinkMenuRow::Kind::Command, id, en, es, cmd, enabled});
  };
  if (in.has_link) {
    command(kIdOpen, L"Open link", L"Abrir enlace", LinkCommand::Open, true);
    command(kIdOpenBackground, L"Open link in new tab", L"Abrir enlace en una pesta\u00f1a nueva",
            LinkCommand::OpenBackground, in.link_actionable);
    command(kIdOpenForeground, L"Open link in foreground tab",
            L"Abrir enlace en una pesta\u00f1a en primer plano", LinkCommand::OpenForeground,
            in.link_actionable);
    command(kIdCopyLink, L"Copy link address", L"Copiar direcci\u00f3n del enlace",
            LinkCommand::CopyAddress, true);
    command(kIdSaveLink, L"Save link as\u2026", L"Guardar enlace como\u2026",
            LinkCommand::SaveLink, in.link_actionable && in.can_save);
    rows.push_back({LinkMenuRow::Kind::Separator, 0, L"", L"", LinkCommand::Open, true});
  }
  if (in.has_image) {
    command(kIdOpenImage, L"Open image in new tab", L"Abrir imagen en una pesta\u00f1a nueva",
            LinkCommand::OpenImage, true);
    command(kIdCopyImage, L"Copy image address", L"Copiar direcci\u00f3n de la imagen",
            LinkCommand::CopyImageAddress, true);
    command(kIdSaveImage, L"Save image as\u2026", L"Guardar imagen como\u2026",
            LinkCommand::SaveImage, in.can_save);
    rows.push_back({LinkMenuRow::Kind::Separator, 0, L"", L"", LinkCommand::Open, true});
  }
  if (in.has_selection) {
    command(kIdCopySelection, L"Copy", L"Copiar", LinkCommand::CopySelection, true);
  }
  if (in.can_copy_page) {
    command(kIdCopyPage, L"Copy page address", L"Copiar direcci\u00f3n de la p\u00e1gina",
            LinkCommand::CopyPageAddress, true);
  }
  while (!rows.empty() && rows.back().kind == LinkMenuRow::Kind::Separator) rows.pop_back();
  return rows;
}

// Target name for a link opened by the shell. A page that names a target
// (_blank, or any named browsing context) expects the opener relation; an
// unnamed link opened by a shell command does not, so the new tab is not
// script-connected to the page it came from.
inline std::string TargetForShellOpen(const std::string& page_target) {
  if (page_target == "_self" || page_target == "_top" || page_target == "_parent") return {};
  return page_target;
}

}  // namespace nort::links
