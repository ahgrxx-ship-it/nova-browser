#pragma once
#include <windows.h>
#include <filesystem>

bool SelectStartupProfile();
bool ChooseNextProfile(HWND owner);
bool ShowNortSettings(HWND owner, bool& restore_tabs);
bool ConsumeDownloadSettingsRequest();
bool ConsumeFeatherSettingsRequest();
bool WelcomeRestorePreference(bool& restore_tabs);
bool NortRestartRequested();
void CancelNortRestart();
void RestartNortAfterShutdown();

const std::filesystem::path& CurrentProfile();
bool UseTemporaryEngine();
bool UseGoogleSearch();
bool NortSpanish();
const wchar_t* NortText(const wchar_t* english, const wchar_t* spanish);
bool ImportAtStartup();
