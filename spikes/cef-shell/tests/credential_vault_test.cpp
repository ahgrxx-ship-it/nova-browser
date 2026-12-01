#include "credential_vault.h"

#include <iostream>
#include <vector>
#include <windows.h>

int main() {
  using namespace nort::credentials;
  const std::vector<std::uint8_t> secret{'s','y','n','t','h','e','t','i','c'};
  std::vector<std::uint8_t> envelope, decoded;
  auto require = [](bool ok) { if (!ok) { std::cerr << "Credential boundary check failed\n"; ExitProcess(1); } };
  require(ProtectSynthetic(L"default", L"https://example.com", secret, envelope));
  require(envelope != secret);
  require(UnprotectSynthetic(L"default", L"https://example.com", envelope, decoded));
  require(decoded == secret);
  require(!UnprotectSynthetic(L"default", L"https://example.com", envelope, envelope));
  require(!UnprotectSynthetic(L"other", L"https://example.com", envelope, decoded));
  require(decoded.empty());
  require(!UnprotectSynthetic(L"default", L"https://other.example", envelope, decoded));
  envelope[envelope.size()/2] ^= 1;
  require(!UnprotectSynthetic(L"default", L"https://example.com", envelope, decoded));
  require(!ProtectSynthetic(L"default", L"http://example.com", secret, envelope));
  require(!ProtectSynthetic(L"default", L"https://user:pass@example.com", secret, envelope));
  require(!ProtectSynthetic(L"default", L"https://example.com/path", secret, envelope));
  require(!ProtectSynthetic(L"../other", L"https://example.com", secret, envelope));
  Clear(decoded);
  std::cout << "DPAPI synthetic profile/origin boundary checks passed\n";
}
