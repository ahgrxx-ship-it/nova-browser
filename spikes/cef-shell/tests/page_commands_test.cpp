#include "page_commands.h"
#include "internal_navigation.h"

using namespace nort::atlas;
static_assert(PageShortcut('F', true, false, false) == PageCommand::Find);
static_assert(PageShortcut('P', true, false, false) == PageCommand::Print);
static_assert(PageShortcut('S', true, false, false) == PageCommand::Save);
static_assert(PageShortcut(0x72, false, false, false) == PageCommand::FindNext);
static_assert(PageShortcut(0x72, false, true, false) == PageCommand::FindPrevious);
static_assert(!PageShortcut('P', false, false, false));
static_assert(!PageShortcut('F', true, false, true));
static_assert(!PageShortcut('S', true, true, false));
static_assert(!PageShortcut('T', true, false, false));
static_assert(PageShortcut(0xBB, true, false, false) == PageCommand::ZoomIn);
static_assert(PageShortcut(0xBB, true, true, false) == PageCommand::ZoomIn);
static_assert(PageShortcut(0xBD, true, false, false) == PageCommand::ZoomOut);
static_assert(PageShortcut('0', true, false, false) == PageCommand::ZoomReset);
static_assert(!PageShortcut('0', true, true, false));
static_assert(!PageShortcut(0xBB, false, false, false));
static_assert(TabShortcut('T', true, false, false) == TabCommand::NewTab);
static_assert(TabShortcut('W', true, false, false) == TabCommand::CloseTab);
static_assert(TabShortcut('T', true, true, false) == TabCommand::ReopenClosed);
static_assert(TabShortcut('A', true, true, false) == TabCommand::SearchTabs);
static_assert(TabShortcut('K', true, false, false) == TabCommand::CommandCenter);
static_assert(TabShortcut(0x09, true, false, false) == TabCommand::NextTab);
static_assert(TabShortcut(0x09, true, true, false) == TabCommand::PreviousTab);
static_assert(!TabShortcut('T', true, true, true));
static_assert(!TabShortcut('T', false, true, false));
static_assert(!TabShortcut('R', true, true, false));
static_assert(InternalPageAllowed("chrome", "extensions", "/", "id=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", true));
static_assert(InternalPageAllowed("chrome", "extensions", "/", "errors=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", true));
static_assert(!InternalPageAllowed("chrome", "extensions", "/", "", false));
static_assert(!InternalPageAllowed("https", "extensions", "/", "", true));
static_assert(!InternalPageAllowed("chrome", "settings", "/", "", true));
static_assert(!InternalPageAllowed("chrome", "extensions", "/other", "", true));
static_assert(InternalPageAllowed("chrome", "sandbox", "/", "", false));
static_assert(!InternalPageAllowed("chrome", "sandbox", "/", "arbitrary=1", true));
int main() { return 0; }
