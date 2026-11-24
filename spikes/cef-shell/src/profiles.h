#pragma once
#include <windows.h>
#include <filesystem>

// Resolve the application root once, before CEF starts. The default profile
// keeps the Mission 007 database at its original location across upgrades.
bool SelectStartupProfile();
bool ChooseNextProfile(HWND owner);
const std::filesystem::path& CurrentProfile();
bool UseTemporaryEngine();
bool UseGoogleSearch();
bool ImportAtStartup();
