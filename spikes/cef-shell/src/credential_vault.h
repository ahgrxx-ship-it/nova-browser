#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace nort::credentials {
// Experimental encryption boundary only. No page bridge, collection or autofill.
// The caller must derive the profile identifier and HTTPS origin from trusted
// browser state and retain only ciphertext on disk. Real credentials are gated
// until a complete storage/UI/origin review has passed.
// Input and output must use distinct buffers. Output is cleared on failure,
// except for rejected overlapping buffers, which remain untouched.
bool ProtectSynthetic(std::wstring_view profile_id, std::wstring_view https_origin,
                      std::span<const std::uint8_t> plaintext,
                      std::vector<std::uint8_t>& ciphertext);
bool UnprotectSynthetic(std::wstring_view profile_id, std::wstring_view https_origin,
                        std::span<const std::uint8_t> ciphertext,
                        std::vector<std::uint8_t>& plaintext);
void Clear(std::vector<std::uint8_t>& bytes);
}
