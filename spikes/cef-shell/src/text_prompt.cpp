#include "text_prompt.h"

#include "prompt_ids.h"
#include "profiles.h"
#include "slate_dialog.h"

#include <algorithm>
#include <utility>

namespace {

struct Prompt {
  std::wstring caption;
  std::wstring label;
  std::wstring value;
  std::size_t limit = 80;
  std::optional<slate::Theme> theme;
  bool accepted = false;
};

void SetLabel(HWND dialog, int id, const wchar_t* english, const wchar_t* spanish) {
  if (const auto control = GetDlgItem(dialog, id)) {
    SetWindowTextW(control, NortText(english, spanish));
  }
}

std::wstring Read(HWND dialog) {
  const auto control = GetDlgItem(dialog, PRM_VALUE);
  const int length = GetWindowTextLengthW(control);
  if (length <= 0) return {};
  std::wstring value(static_cast<std::size_t>(length) + 1, L'\0');
  const int copied = GetWindowTextW(control, value.data(), length + 1);
  value.resize(static_cast<std::size_t>(std::max(copied, 0)));
  return value;
}

std::wstring Trim(std::wstring value) {
  const auto blank = [](wchar_t unit) { return unit == L' ' || unit == L'\t'; };
  while (!value.empty() && blank(value.front())) value.erase(value.begin());
  while (!value.empty() && blank(value.back())) value.pop_back();
  return value;
}

INT_PTR CALLBACK Proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam) {
  auto* prompt = reinterpret_cast<Prompt*>(GetWindowLongPtrW(dialog, DWLP_USER));
  if (message == WM_INITDIALOG) {
    prompt = reinterpret_cast<Prompt*>(lparam);
    SetWindowLongPtrW(dialog, DWLP_USER, lparam);
    prompt->theme.emplace().Init(dialog, 0);
    SetWindowTextW(dialog, prompt->caption.c_str());
    SetDlgItemTextW(dialog, PRM_LABEL, prompt->label.c_str());
    SendDlgItemMessageW(dialog, PRM_VALUE, EM_SETLIMITTEXT,
                        static_cast<WPARAM>(std::min<std::size_t>(prompt->limit, 240)), 0);
    SetDlgItemTextW(dialog, PRM_VALUE, prompt->value.c_str());
    SendDlgItemMessageW(dialog, PRM_VALUE, EM_SETSEL, 0, -1);
    SetLabel(dialog, IDOK, L"Save", L"Guardar");
    SetLabel(dialog, IDCANCEL, L"Cancel", L"Cancelar");
    SetFocus(GetDlgItem(dialog, PRM_VALUE));
    return FALSE;  // The focus move above is the initial focus.
  }
  if (!prompt) return FALSE;
  switch (message) {
    case WM_ERASEBKGND: {
      RECT area{};
      GetClientRect(dialog, &area);
      nort::mono::Backdrop(reinterpret_cast<HDC>(wparam), area, prompt->theme->palette);
      return TRUE;
    }
    case WM_DRAWITEM:
      prompt->theme->Button(*reinterpret_cast<DRAWITEMSTRUCT*>(lparam));
      return TRUE;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLOREDIT:
      return prompt->theme->Colors(message, wparam, lparam, 0);
    case WM_CLOSE:
      EndDialog(dialog, IDCANCEL);
      return TRUE;
    case WM_COMMAND:
      if (LOWORD(wparam) == IDOK) {
        auto value = Trim(Read(dialog));
        if (value.empty() || value.size() > prompt->limit) {
          SetFocus(GetDlgItem(dialog, PRM_VALUE));
          return TRUE;
        }
        prompt->value = std::move(value);
        prompt->accepted = true;
        EndDialog(dialog, IDOK);
        return TRUE;
      }
      if (LOWORD(wparam) == IDCANCEL) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
      }
      break;
  }
  return FALSE;
}

}  // namespace

std::optional<std::wstring> PromptText(HWND owner, const std::wstring& caption,
                                       const std::wstring& label,
                                       const std::wstring& initial,
                                       std::size_t limit) {
  if (limit == 0) return std::nullopt;
  Prompt prompt;
  prompt.caption = caption;
  prompt.label = label;
  prompt.value = initial.substr(0, std::min(initial.size(), static_cast<std::size_t>(240)));
  prompt.limit = limit;
  if (DialogBoxParamW(GetModuleHandleW(L"NORT.dll"), MAKEINTRESOURCEW(IDD_TEXT_PROMPT), owner,
                      Proc, reinterpret_cast<LPARAM>(&prompt)) != IDOK ||
      !prompt.accepted) {
    return std::nullopt;
  }
  return prompt.value;
}
