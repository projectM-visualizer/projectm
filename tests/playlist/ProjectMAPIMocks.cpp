/**
 * This file defines the few projectM API calls used in the playlist library. We're not interested
 * in their implementation in this test suite.
 */

#include "ProjectMAPIMocks.h"

#include <projectM-4/projectM.h>
#include <projectM-4/projectM_export.h>

#include <string>
#include <vector>

namespace {

projectm_preset_switch_failed_event s_failedCallback{nullptr};
void* s_failedUserData{nullptr};
bool (*s_failPredicate)(const char*){nullptr};
std::vector<std::string> s_loadedPresets;

} // namespace

void projectm_test_set_load_failure_predicate(bool (*predicate)(const char* filename))
{
    s_failPredicate = predicate;
}

void projectm_test_clear_loaded_presets()
{
    s_loadedPresets.clear();
}

auto projectm_test_loaded_presets() -> const std::vector<std::string>&
{
    return s_loadedPresets;
}

PROJECTM_EXPORT void projectm_set_preset_switch_requested_event_callback(projectm_handle,
                                                                         projectm_preset_switch_requested_event,
                                                                         void*)
{
}

PROJECTM_EXPORT void projectm_set_preset_switch_failed_event_callback(projectm_handle,
                                                                      projectm_preset_switch_failed_event callback,
                                                                      void* userData)
{
    s_failedCallback = callback;
    s_failedUserData = userData;
}

PROJECTM_EXPORT void projectm_load_preset_file(projectm_handle, const char* filename, bool)
{
    std::string name = filename != nullptr ? filename : std::string();
    s_loadedPresets.push_back(name);

    if (s_failPredicate != nullptr && s_failPredicate(name.c_str()) && s_failedCallback != nullptr)
    {
        s_failedCallback(name.c_str(), "load failed", s_failedUserData);
    }
}
