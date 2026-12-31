#pragma once

#include <string>
#include <vector>

/**
 * Test controls for the projectM API stubs linked into the playlist unit tests.
 * A null predicate loads every preset successfully.
 */
void projectm_test_set_load_failure_predicate(bool (*predicate)(const char* filename));

void projectm_test_clear_loaded_presets();

auto projectm_test_loaded_presets() -> const std::vector<std::string>&;
