#include "page_commands.h"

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
int main() { return 0; }
