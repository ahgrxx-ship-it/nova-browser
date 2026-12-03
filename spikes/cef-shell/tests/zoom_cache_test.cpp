#include "zoom_cache.h"

#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>

int main() {
  nort::zoom::Cache cache;
  double level = 0.0;
  assert(!cache.Lookup(L"example.com", &level));

  cache.Record(L"example.com", 1.25);
  assert(cache.Lookup(L"example.com", &level));
  assert(level == 1.25);
  // Hosts are normalized so a differently cased address still hits.
  assert(cache.Lookup(L"Example.COM", &level));
  assert(level == 1.25);
  // A later value for the same host replaces the old one.
  cache.Record(L"example.com", 0.0);
  assert(cache.Lookup(L"example.com", &level));
  assert(level == 0.0);
  // Zero is a real level, not "missing".
  assert(cache.Lookup(L"EXAMPLE.com", &level));
  assert(level == 0.0);
  // Empty hosts and NaN never enter the cache.
  cache.Record(L"", 2.0);
  cache.Record(L"nan.example", std::nan(""));
  assert(!cache.Lookup(L"nan.example", &level));
  assert(!cache.Lookup(L"", &level));

  // The cache is bounded: filling past the limit resets it instead of growing.
  cache.Clear();
  for (std::size_t i = 0; i < nort::zoom::Cache::kMaxHosts; ++i) {
    cache.Record(L"host" + std::to_wstring(i) + L".example", 0.1);
  }
  assert(cache.Size() == nort::zoom::Cache::kMaxHosts);
  cache.Record(L"one-more.example", 0.2);
  assert(cache.Size() <= nort::zoom::Cache::kMaxHosts);
  assert(cache.Lookup(L"one-more.example", &level));
  assert(level == 0.2);

  // Repeated lookups are cheap enough to sit on the navigation path.
  cache.Clear();
  for (std::size_t i = 0; i < 200; ++i) {
    cache.Record(L"site" + std::to_wstring(i) + L".example", 0.5);
  }
  const auto begin = std::chrono::steady_clock::now();
  std::size_t hits = 0;
  for (int round = 0; round < 100000; ++round) {
    if (cache.Lookup(L"Site42.example", &level)) ++hits;
  }
  const auto elapsed = std::chrono::duration<double, std::micro>(
      std::chrono::steady_clock::now() - begin);
  assert(hits == 100000);
  std::printf("zoom cache: %zu hosts, %.3f us per lookup\n", cache.Size(),
              elapsed.count() / 100000.0);
  return 0;
}
