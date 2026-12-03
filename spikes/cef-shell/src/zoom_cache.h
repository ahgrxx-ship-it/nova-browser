#pragma once

// Per-host zoom levels the shell already knows.
//
// Every completed main-frame load used to ask the storage worker for the host's
// zoom level, even when that host had been visited minutes earlier. The cache
// answers the repeated question in memory; a miss still asks the worker, so the
// stored profile stays the source of truth and a wrong entry can only come from
// a level this session itself set.
#include <cstddef>
#include <cwctype>
#include <string>
#include <unordered_map>

namespace nort::zoom {

class Cache {
 public:
  // Bounded on purpose: an endless session should not retain one entry per host
  // it ever saw. A reset only costs the next lookup per host a worker round trip.
  static constexpr std::size_t kMaxHosts = 512;

  static std::wstring Normalize(const std::wstring& host) {
    std::wstring key(host);
    for (auto& ch : key) {
      if (ch < 128) ch = static_cast<wchar_t>(std::towlower(ch));
    }
    return key;
  }

  void Record(const std::wstring& host, double level) {
    if (host.empty() || level != level) return;  // NaN never enters the cache.
    const auto key = Normalize(host);
    if (levels_.find(key) == levels_.end() && levels_.size() >= kMaxHosts) levels_.clear();
    levels_[key] = level;
  }

  bool Lookup(const std::wstring& host, double* level) const {
    if (host.empty() || level == nullptr) return false;
    const auto entry = levels_.find(Normalize(host));
    if (entry == levels_.end()) return false;
    *level = entry->second;
    return true;
  }

  void Clear() { levels_.clear(); }
  std::size_t Size() const { return levels_.size(); }

 private:
  std::unordered_map<std::wstring, double> levels_;
};

}  // namespace nort::zoom
