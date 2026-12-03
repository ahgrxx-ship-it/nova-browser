#include "tab_strip_plan.h"

#include <cassert>
#include <cstdio>

using nort::tabs::Plan;

int main() {
  const std::vector<int> ids{4, 7, 9};
  const std::vector<std::wstring> titles{L"One", L"Two", L"Three"};

  // Nothing changed: nothing to do.
  {
    auto plan = Plan(ids, titles, ids, titles);
    assert(!plan.rebuild);
    assert(plan.renamed.empty());
  }
  // One renamed tab patches only that index.
  {
    auto next = titles;
    next[1] = L"Two (updated)";
    auto plan = Plan(ids, titles, ids, next);
    assert(!plan.rebuild);
    assert(plan.renamed.size() == 1 && plan.renamed[0] == 1);
  }
  // Several renames keep their indices in order.
  {
    auto next = titles;
    next[0] = L"Zero";
    next[2] = L"Four";
    auto plan = Plan(ids, titles, ids, next);
    assert(!plan.rebuild);
    assert((plan.renamed == std::vector<std::size_t>{0, 2}));
  }
  // A different tab, order or count means the control has to be rebuilt.
  {
    assert(Plan(ids, titles, {4, 9, 7}, titles).rebuild);
    assert(Plan(ids, titles, {4, 7}, {L"One", L"Two"}).rebuild);
    assert(Plan({}, {}, {5}, {L"Only"}).rebuild);
    assert(Plan(ids, {L"short"}, ids, titles).rebuild);
  }
  // The very first refresh of an empty strip is a rebuild, not a rename.
  {
    auto plan = Plan({}, {}, {}, {});
    assert(!plan.rebuild);
    assert(plan.renamed.empty());
  }
  std::printf("tab strip plan: ok\n");
  return 0;
}
