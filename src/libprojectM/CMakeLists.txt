add_compile_definitions(
        DATADIR_PATH="${PROJECTM_DATADIR_PATH}"
        $<IF:$<PLATFORM_ID:Darwin>,GL_SILENCE_DEPRECATION,>
        $<IF:$<OR:$<PLATFORM_ID:Windows>,$<PLATFORM_ID:WindowsStore>>,NOMINMAX,>
        $<IF:$<OR:$<PLATFORM_ID:Windows>,$<PLATFORM_ID:WindowsStore>>,WIN32_LEAN_AND_MEAN,>
        $<IF:$<OR:$<PLATFORM_ID:Windows>,$<PLATFORM_ID:WindowsStore>>,STBI_NO_DDS,>
        )

include_directories(
        "${PROJECTM_SOURCE_DIR}/vendor/glad/include"
        )

# All code using the glad headers needs the prefixed glad symbol names, see cmake/VendoredSymbols.cmake.
add_compile_options(${PROJECTM_GLAD_FORCE_INCLUDE})

add_subdirectory(Audio)
add_subdirectory(MilkdropPreset)
add_subdirectory(Renderer)
add_subdirectory(UserSprites)

add_library(projectM_main OBJECT
        "${PROJECTM_EXPORT_HEADER}"
        Logging.cpp
        Logging.hpp
        Preset.hpp
        PresetFactory.cpp
        PresetFactory.hpp
        PresetFactoryManager.cpp
        PresetFactoryManager.hpp
        ProjectM.cpp
        ProjectM.hpp
        ProjectMCWrapper.cpp
        ProjectMCWrapper.hpp
        TimeKeeper.cpp
        TimeKeeper.hpp
        Utils.cpp
        Utils.hpp
        )

target_link_libraries(projectM_main
        PUBLIC
        Audio
        MilkdropPreset
        Renderer
        hlslparser
        stb_image
        libprojectM::API
        ${PROJECTM_FILESYSTEM_LIBRARY}
        )

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    target_link_libraries(projectM_main
            PUBLIC
            "-framework CoreFoundation"
            )
endif()

target_include_directories(projectM_main
        PRIVATE
        "${PROJECTM_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/Renderer"
        "${PROJECTM_SOURCE_DIR}/vendor/hlslparser/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/MilkdropPreset"
        "${MSVC_EXTRA_INCLUDE_DIR}"
        )

# The objects of an external projectM-Eval library can't be pulled in, it has to be linked instead.
get_target_property(PROJECTM_EVAL_IMPORTED projectM::Eval IMPORTED)

# CMake cannot combine multiple static libraries using target_link_libraries.
# This syntax will pull in the compiled object files into the final library.
add_library(projectM
        ${PROJECTM_DUMMY_SOURCE_FILE} # CMake needs at least one "real" source file.
        $<TARGET_OBJECTS:Audio>
        $<TARGET_OBJECTS:MilkdropPreset>
        $<TARGET_OBJECTS:Renderer>
        $<TARGET_OBJECTS:UserSprites>
        $<TARGET_OBJECTS:hlslparser>
        $<TARGET_OBJECTS:stb_image>
        $<TARGET_OBJECTS:projectM_main>
        $<$<NOT:$<BOOL:${PROJECTM_EVAL_IMPORTED}>>:$<TARGET_OBJECTS:projectM::Eval>>
        $<TARGET_OBJECTS:glad_obj>
        )

target_include_directories(projectM
        PUBLIC
        "$<INSTALL_INTERFACE:${PROJECTM_INCLUDE_DIR}>"
        )

if(ENABLE_CXX_INTERFACE)
    target_include_directories(projectM
            PUBLIC
            "$<INSTALL_INTERFACE:${PROJECTM_INCLUDE_DIR}/projectM-4>"
            )
endif()

# PROJECTM_OPENGL_LIBRARIES is present for WIN32/Desktop GL only
target_link_libraries(projectM
        PUBLIC
        ${PROJECTM_OPENGL_LIBRARIES}
        libprojectM::API
        ${PROJECTM_FILESYSTEM_LIBRARY}
        )

if(PROJECTM_EVAL_IMPORTED)
    if(BUILD_SHARED_LIBS)
        target_link_libraries(projectM
                PRIVATE
                projectM::Eval
                )
    else()
        target_link_libraries(projectM
                PUBLIC
                projectM::Eval
                )
    endif()
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    target_link_libraries(projectM
            PUBLIC
            "-framework CoreFoundation"
            )
endif()

set_target_properties(projectM PROPERTIES
        VERSION "${PROJECTM_LIB_VERSION}"
        SOVERSION "${PROJECTM_SO_VERSION}"
        FOLDER libprojectM
        OUTPUT_NAME ${PROJECTM_LIBRARY_BASE_OUTPUT_NAME}
        )

if(BUILD_SHARED_LIBS)
    # If the C++ interface was requested, enable all exports. Otherwise,
    # we only enable API exports for the C wrapper, and disable it for all other files.
    if(ENABLE_CXX_INTERFACE)
        target_compile_definitions(projectM_main
                PRIVATE
                projectM_api_EXPORTS
                )
    else()
        # Using PROJECTM_CXX_STATIC_DEFINE has precedence over projectM_api_EXPORTS,
        # so all PROJECTM_CXX_EXPORT macros are removed.
        target_compile_definitions(projectM_main
                PRIVATE
                PROJECTM_CXX_STATIC_DEFINE
                )

        set_source_files_properties(ProjectMCWrapper.cpp PROPERTIES
                COMPILE_DEFINITIONS projectM_api_EXPORTS
                )
    endif()

    target_link_libraries(projectM
            PUBLIC
            ${CMAKE_DL_LIBS}
            )

    if(ENABLE_MACOS_FRAMEWORK)
        include(MacOSFramework)

        # Get C API headers from the API target
        get_target_property(_c_api_headers projectM_api PUBLIC_HEADER)
        if(NOT _c_api_headers OR _c_api_headers STREQUAL "_c_api_headers-NOTFOUND")
            message(FATAL_ERROR "projectM_api target has no PUBLIC_HEADER property set")
        endif()

        # C++ headers with directory structure (only when C++ interface is enabled)
        set(_cxx_headers "")
        if(ENABLE_CXX_INTERFACE)
            set(_cxx_headers
                    "${CMAKE_CURRENT_SOURCE_DIR}/Audio/AudioConstants.hpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Audio/FrameAudioData.hpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Audio/Loudness.hpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Audio/MilkdropFFT.hpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Audio/PCM.hpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Audio/WaveformAligner.hpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/RenderContext.hpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/TextureTypes.hpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Logging.hpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/ProjectM.hpp"
                    )
        endif()

        create_macos_framework(
                TARGET projectM
                FRAMEWORK_NAME ${PROJECTM_LIBRARY_BASE_OUTPUT_NAME}
                IDENTIFIER com.github.projectm-visualizer.projectM
                VERSION "${PROJECT_VERSION}"
                C_HEADERS ${_c_api_headers}
                CXX_HEADERS ${_cxx_headers}
                HEADER_BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}"
        )
    endif()
else()
    target_compile_definitions(projectM_main
            PUBLIC
            PROJECTM_STATIC_DEFINE
            PROJECTM_CXX_STATIC_DEFINE
            )

    target_compile_definitions(projectM
            INTERFACE
            PROJECTM_STATIC_DEFINE
            PROJECTM_CXX_STATIC_DEFINE
            )

    set_target_properties(projectM PROPERTIES
            OUTPUT_NAME ${PROJECTM_LIBRARY_BASE_OUTPUT_NAME}
            FOLDER libprojectM
            )
endif()

add_library(libprojectM::projectM ALIAS projectM)

if(ENABLE_INSTALL)

    if(ENABLE_MACOS_FRAMEWORK)
        # Install the manually-built framework
        install_macos_framework(
                TARGET projectM
                DESTINATION "${PROJECTM_LIB_DIR}"
                COMPONENT Runtime
        )
        # Frameworks are used directly without CMake find_package, so skip target exports
        # Headers are bundled in the framework, so no separate header installation needed
    else()
        install(TARGETS projectM
                EXPORT libprojectMTargets
                LIBRARY DESTINATION "${PROJECTM_LIB_DIR}" COMPONENT Runtime
                RUNTIME DESTINATION "${PROJECTM_RUNTIME_DIR}" COMPONENT Runtime
                ARCHIVE DESTINATION "${PROJECTM_LIB_DIR}" COMPONENT Devel
                PUBLIC_HEADER DESTINATION "${PROJECTM_INCLUDE_DIR}/projectM-4" COMPONENT Devel
                )

        if(ENABLE_CXX_INTERFACE)
            install(FILES
                    Audio/AudioConstants.hpp
                    Audio/FrameAudioData.hpp
                    Audio/Loudness.hpp
                    Audio/MilkdropFFT.hpp
                    Audio/PCM.hpp
                    Audio/WaveformAligner.hpp
                    DESTINATION "${PROJECTM_INCLUDE_DIR}/projectM-4/Audio"
                    COMPONENT Devel
                    )

            install(FILES
                    Renderer/RenderContext.hpp
                    Renderer/TextureTypes.hpp
                    DESTINATION "${PROJECTM_INCLUDE_DIR}/projectM-4/Renderer"
                    COMPONENT Devel
                    )

            install(FILES
                    Logging.hpp
                    ProjectM.hpp
                    DESTINATION "${PROJECTM_INCLUDE_DIR}/projectM-4"
                    COMPONENT Devel
                    )
        endif()

        # CMake target exports

        # For use from a local projectM build tree (without installing)
        export(TARGETS
                projectM_api
                projectM
                NAMESPACE libprojectM::
                FILE projectM-exports.cmake
                )


        # For use from an installed package (system install, vcpkg, homebrew etc.)
        include(CMakePackageConfigHelpers)

        write_basic_package_version_file(
                "${CMAKE_CURRENT_BINARY_DIR}/libprojectM/projectM4ConfigVersion.cmake"
                VERSION ${PROJECT_VERSION}
                COMPATIBILITY AnyNewerVersion
                )

        configure_package_config_file(projectM4Config.cmake.in
                "${CMAKE_CURRENT_BINARY_DIR}/libprojectM/projectM4Config.cmake"
                INSTALL_DESTINATION "${PROJECTM_LIB_DIR}/cmake/projectM4"
                PATH_VARS PROJECTM_BIN_DIR PROJECTM_INCLUDE_DIR
                )

    install(FILES
            "${CMAKE_CURRENT_BINARY_DIR}/libprojectM/projectM4ConfigVersion.cmake"
            "${CMAKE_CURRENT_BINARY_DIR}/libprojectM/projectM4Config.cmake"
            DESTINATION "${PROJECTM_LIB_DIR}/cmake/projectM4"
            COMPONENT Devel
            )

        install(EXPORT libprojectMTargets
                FILE projectM4Targets.cmake
                NAMESPACE libprojectM::
                DESTINATION "${PROJECTM_LIB_DIR}/cmake/projectM4"
                COMPONENT Devel
                )
    endif() # NOT ENABLE_MACOS_FRAMEWORK

    # pkg-config export, only supported on UNIX systems (not for frameworks).
    if(UNIX AND NOT ENABLE_MACOS_FRAMEWORK)
        include(GeneratePkgConfigFiles)

        if(ENABLE_BOOST_FILESYSTEM)
            # Since there are many different CMake scripts out there to find Boost, e.g. Gentoo has its own Find module,
            # it's very hard to extract the proper library names and paths from the Boost package targets and convert them
            # into pkgconfig's expected format.
            # We will just assume the build uses Boost from the default location (e.g. not a custom CMAKE_PREFIX_PATH) and
            # the library name is correct.
            set(PKGCONFIG_LIBS "${PKGCONFIG_LIBS} -lboost_filesystem")
        endif()

        if(PROJECTM_EVAL_IMPORTED AND NOT BUILD_SHARED_LIBS)
            set(PKGCONFIG_PACKAGE_REQUIREMENTS_ALL "projectm-eval")
        endif()

        set(PKGCONFIG_PACKAGE_NAME "${PROJECTM_LIBRARY_BASE_OUTPUT_NAME}")
        set(PKGCONFIG_PACKAGE_DESCRIPTION "projectM Music Visualizer")

        generate_pkg_config_files(projectM ${PROJECTM_LIBRARY_BASE_OUTPUT_NAME})

    endif()

endif()
