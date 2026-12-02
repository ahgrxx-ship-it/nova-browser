#pragma once

#include <windows.h>

#include <cstddef>
#include <optional>
#include <string>

// Modal single-line prompt. Returns no value when the user cancels or leaves
// the field blank. The value is trimmed and capped so it can never exceed the
// length the policy already accepts for a stored name.
std::optional<std::wstring> PromptText(HWND owner, const std::wstring& caption,
                                       const std::wstring& label,
                                       const std::wstring& initial,
                                       std::size_t limit = 80);
