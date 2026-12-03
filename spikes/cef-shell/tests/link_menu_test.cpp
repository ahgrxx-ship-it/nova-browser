#include "link_menu.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Expect(bool ok, const char* what) {
  if (ok) return;
  std::printf("FAIL %s\n", what);
  ++failures;
}

using nort::links::Action;
using nort::links::ClickContext;

ClickContext Link(bool control = false, bool shift = false, bool alt = false) {
  ClickContext click;
  click.is_link = true;
  click.control = control;
  click.shift = shift;
  click.alt = alt;
  return click;
}

void TestClicks() {
  Expect(nort::links::ResolveClick(Link()) == Action::Ignore, "plain click stays in place");
  Expect(nort::links::ResolveClick(Link(true)) == Action::OpenBackground, "ctrl opens background");
  Expect(nort::links::ResolveClick(Link(true, true)) == Action::OpenForeground,
         "ctrl+shift opens foreground");
  Expect(nort::links::ResolveClick(Link(false, true)) == Action::OpenForeground,
         "shift opens a separate tab");
  Expect(nort::links::ResolveClick(Link(false, false, true)) == Action::Ignore,
         "alt stays with the platform");
  Expect(nort::links::ResolveClick(Link(true, false, true)) == Action::Ignore,
         "ctrl+alt stays with the platform");
  auto handled = Link(true);
  handled.page_handled = true;
  Expect(nort::links::ResolveClick(handled) == Action::Ignore,
         "a page that already opened the link is never opened twice");
  ClickContext not_link = Link(true);
  not_link.is_link = false;
  Expect(nort::links::ResolveClick(not_link) == Action::Ignore, "text clicks are not links");
}

void TestDestinations() {
  auto web = [](const std::string& scheme, const std::string& host,
                const std::string& user = {}, const std::string& password = {}) {
    nort::links::Destination link;
    link.scheme = scheme;
    link.host = host;
    link.username = user;
    link.password = password;
    link.spec = scheme + "://" + host + "/";
    return link;
  };
  Expect(nort::links::IsActionableLink(web("https", "example.com")), "https is actionable");
  Expect(nort::links::IsActionableLink(web("http", "example.com")), "http is actionable");
  Expect(!nort::links::IsActionableLink(web("javascript", "example.com")), "javascript rejected");
  Expect(!nort::links::IsActionableLink(web("file", "C:")), "file rejected");
  Expect(!nort::links::IsActionableLink(web("data", "text")), "data rejected");
  Expect(!nort::links::IsActionableLink(web("chrome", "extensions")), "chrome rejected");
  Expect(!nort::links::IsActionableLink(web("https", "nort.invalid")), "placeholder rejected");
  Expect(!nort::links::IsActionableLink(web("https", "example.com", "user")), "credentials rejected");
  Expect(!nort::links::IsActionableLink(web("https", "example.com", "", "secret")),
         "password rejected");
  Expect(!nort::links::IsActionableLink(web("https", "")), "empty host rejected");
  nort::links::Destination empty;
  Expect(!nort::links::IsActionableLink(empty), "empty link rejected");
}

const nort::links::LinkMenuRow* Find(const std::vector<nort::links::LinkMenuRow>& rows, int id) {
  for (const auto& row : rows) if (row.id == id) return &row;
  return nullptr;
}

std::size_t Separators(const std::vector<nort::links::LinkMenuRow>& rows) {
  std::size_t count = 0;
  for (const auto& row : rows) if (row.kind == nort::links::LinkMenuRow::Kind::Separator) ++count;
  return count;
}

void TestMenu() {
  nort::links::LinkMenuInput link;
  link.has_link = true;
  link.link_actionable = true;
  link.can_copy_page = true;
  link.can_save = true;
  const auto full = nort::links::BuildLinkMenu(link);
  Expect(Find(full, nort::links::kIdOpen) != nullptr, "open link present");
  Expect(Find(full, nort::links::kIdOpenBackground) != nullptr, "background present");
  Expect(Find(full, nort::links::kIdOpenForeground) != nullptr, "foreground present");
  Expect(Find(full, nort::links::kIdCopyLink) != nullptr, "copy address present");
  Expect(Find(full, nort::links::kIdSaveLink) != nullptr, "save present when backend exists");
  Expect(full.back().kind != nort::links::LinkMenuRow::Kind::Separator,
         "no trailing separator");
  Expect(Separators(full) == 1, "one separator after a link block");

  auto unsafe = link;
  unsafe.link_actionable = false;
  const auto unsafe_rows = nort::links::BuildLinkMenu(unsafe);
  Expect(Find(unsafe_rows, nort::links::kIdOpen) != nullptr, "unsafe link still opens");
  Expect(Find(unsafe_rows, nort::links::kIdOpenBackground) &&
             !Find(unsafe_rows, nort::links::kIdOpenBackground)->enabled,
         "unsafe link cannot be re-opened by the shell");
  Expect(Find(unsafe_rows, nort::links::kIdSaveLink) &&
             !Find(unsafe_rows, nort::links::kIdSaveLink)->enabled,
         "unsafe link cannot be saved");

  auto alloy = link;
  alloy.can_save = false;
  Expect(!Find(nort::links::BuildLinkMenu(alloy), nort::links::kIdSaveLink)->enabled,
         "save greyed without a backend");

  nort::links::LinkMenuInput page;
  page.has_selection = true;
  page.has_image = true;
  const auto page_rows = nort::links::BuildLinkMenu(page);
  Expect(Find(page_rows, nort::links::kIdOpenImage) != nullptr, "image opens");
  Expect(Find(page_rows, nort::links::kIdCopySelection) != nullptr, "selection copies");
  Expect(Find(page_rows, nort::links::kIdOpen) == nullptr, "no link commands on plain text");

  nort::links::LinkMenuInput nothing;
  Expect(nort::links::BuildLinkMenu(nothing).size() == 1,
         "plain page offers only the page address");
  nothing.can_copy_page = false;
  Expect(nort::links::BuildLinkMenu(nothing).empty(), "nothing honest to offer");

  // Ordering: link block, image block, then text commands.
  const auto ordered = nort::links::BuildLinkMenu([]{ 
    nort::links::LinkMenuInput in;
    in.has_link = in.link_actionable = in.has_image = in.has_selection = in.can_copy_page = true;
    in.can_save = true;
    return in;
  }());
  Expect(Separators(ordered) == 2, "two separators for three blocks");
  Expect(ordered.front().id == nort::links::kIdOpen, "link block first");
  Expect(ordered.back().id == nort::links::kIdCopyPage, "page address last");
}

void TestTargets() {
  Expect(nort::links::TargetForShellOpen("") == "", "unnamed link opens unnamed");
  Expect(nort::links::TargetForShellOpen("_blank") == "_blank", "blank target preserved");
  Expect(nort::links::TargetForShellOpen("oauth") == "oauth", "named target preserved");
  Expect(nort::links::TargetForShellOpen("_self").empty(), "self is not a popup");
  Expect(nort::links::TargetForShellOpen("_top").empty(), "top is not a popup");
  Expect(nort::links::TargetForShellOpen("_parent").empty(), "parent is not a popup");
}

}  // namespace

int main() {
  TestClicks();
  TestDestinations();
  TestMenu();
  TestTargets();
  if (failures == 0) std::printf("link_menu: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
