/**
 * @file playlist_memory.h
 * @copyright 2003-2025 projectM Team
 * @brief Memory allocation/deallocation helpers.
 * @since 4.0.0
 *
 * projectM -- Milkdrop-esque visualisation SDK
 * Copyright (C)2003-2024 projectM Team
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 * See 'LICENSE.txt' included within this release
 *
 */

#pragma once

#include "projectM-4/playlist_types.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Frees a char pointer returned by any of the playlist API functions.
 *
 * Please only use this function with char pointers returned by the playlist library, and don't use
 * other projectM memory management functions with pointers returned by the playlist library.
 *
 * @param string A pointer to a string that should be freed.
 * @since 4.0.0
 */
PROJECTM_PLAYLIST_EXPORT void projectm_playlist_free_string(char* string);

/**
 * @brief Frees a string array returned by any of the playlist API functions.
 *
 * Please only use this function with pointers returned by the playlist library, and don't use
 * other projectM memory management functions with pointers returned by the playlist library.
 *
 * @param array The pointer to the array of strings that should be freed.
 * @since 4.0.0
 */
PROJECTM_PLAYLIST_EXPORT void projectm_playlist_free_string_array(char** array);

/**
 * @brief Frees a wide-character string returned by any of the playlist API functions.
 *
 * @since 4.2.0
 */
PROJECTM_PLAYLIST_EXPORT void projectm_playlist_free_stringW(wchar_t* string);

/**
 * @brief Frees a string returned by any of the playlist API functions. Same as projectm_playlist_free_string().
 *
 * @since 4.2.0
 */
PROJECTM_PLAYLIST_EXPORT void projectm_playlist_free_stringA(char* string);

/**
 * @brief Frees a wide-character string array returned by any of the playlist API functions.
 *
 * @since 4.2.0
 */
PROJECTM_PLAYLIST_EXPORT void projectm_playlist_free_string_arrayW(wchar_t** array);

/**
 * @brief Frees a string array returned by any of the playlist API functions. Same as projectm_playlist_free_string_array().
 *
 * @since 4.2.0
 */
PROJECTM_PLAYLIST_EXPORT void projectm_playlist_free_string_arrayA(char** array);

#ifdef __cplusplus
} // extern "C"
#endif
