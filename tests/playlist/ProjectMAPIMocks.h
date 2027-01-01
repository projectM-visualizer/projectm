#pragma once

#include <string>

// The filenames last passed to the mocked projectm_load_preset_file() and projectm_load_preset_fileW() functions.
extern std::string g_lastLoadedPresetFile;
extern std::wstring g_lastLoadedPresetFileW;
