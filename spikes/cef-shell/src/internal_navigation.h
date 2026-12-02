#pragma once

#include <string_view>

namespace nort::atlas {
constexpr bool InternalPageAllowed(std::string_view scheme, std::string_view host,
                                    std::string_view path, std::string_view query,
                                    bool connected) {
  if (scheme != "chrome" || path != "/") return false;
  // The official extension manager uses query-based detail and error routes.
  // Keep the permission restricted to this page in Chrome Runtime.
  if (host == "extensions") return connected && query.size() <= 4096;
  return query.empty() &&
      (host == "sandbox" || host == "process-internals" || host == "gpu");
}
}  // namespace nort::atlas
