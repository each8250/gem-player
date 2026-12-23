cmake_minimum_required(VERSION 3.21)

# ---------------------------------------------------------------------------
# MSYS2 UCRT64 fallback so that a plain `cmake -G Ninja -B build` works from
# any shell as long as the toolchain lives in the default MSYS2 location.
# ---------------------------------------------------------------------------
if(WIN32 AND NOT CMAKE_PREFIX_PATH)
    if(DEFINED ENV{MINGW_PREFIX} AND EXISTS "$ENV{MINGW_PREFIX}/lib/cmake/Qt6")
        set(CMAKE_PREFIX_PATH "$ENV{MINGW_PREFIX}" CACHE PATH "Qt6 / MSYS2 install prefix")
    elseif(EXISTS "C:/msys64/ucrt64/lib/cmake/Qt6")
        set(CMAKE_PREFIX_PATH "C:/msys64/ucrt64" CACHE PATH "Qt6 / MSYS2 install prefix")
    endif()
endif()

if(WIN32 AND NOT PKG_CONFIG_EXECUTABLE)
    find_program(PKG_CONFIG_EXECUTABLE NAMES pkg-config HINTS "C:/msys64/ucrt64/bin")
endif()

# ---------------------------------------------------------------------------
# Project
# ---------------------------------------------------------------------------
project(GemPlayer VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick Qml OpenGL)
qt_standard_project_setup(REQUIRES 6.5)

find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

# MSYS2's pkg-config can report dependency include directories without the
# MSYS2 root (for example "/ucrt64/include"), which CMake rejects at generate
# time. mpv's own headers only need the package include root, so keep the
# existing directories and drop the ones that do not exist natively.
get_target_property(MPV_INTERFACE_INCLUDES PkgConfig::MPV INTERFACE_INCLUDE_DIRECTORIES)
set(MPV_VALID_INCLUDES "")
foreach(include_dir IN LISTS MPV_INTERFACE_INCLUDES)
    if(IS_DIRECTORY "${include_dir}")
        list(APPEND MPV_VALID_INCLUDES "${include_dir}")
    endif()
endforeach()
list(APPEND MPV_VALID_INCLUDES "${MPV_INCLUDEDIR}")
list(REMOVE_DUPLICATES MPV_VALID_INCLUDES)
set_target_properties(PkgConfig::MPV PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${MPV_VALID_INCLUDES}")

set_source_files_properties(qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
set_source_files_properties(qml/PillButton.qml PROPERTIES QT_RESOURCE_ALIAS PillButton.qml)
set_source_files_properties(qml/PlayPauseButton.qml PROPERTIES QT_RESOURCE_ALIAS PlayPauseButton.qml)
set_source_files_properties(qml/HudSlider.qml PROPERTIES QT_RESOURCE_ALIAS HudSlider.qml)
set_source_files_properties(qml/MuteButton.qml PROPERTIES QT_RESOURCE_ALIAS MuteButton.qml)
set_source_files_properties(qml/SpeedSelector.qml PROPERTIES QT_RESOURCE_ALIAS SpeedSelector.qml)
set_source_files_properties(qml/MenuOverlay.qml PROPERTIES QT_RESOURCE_ALIAS MenuOverlay.qml)
set_source_files_properties(qml/TrackSelector.qml PROPERTIES QT_RESOURCE_ALIAS TrackSelector.qml)
set_source_files_properties(qml/ToolButton.qml PROPERTIES QT_RESOURCE_ALIAS ToolButton.qml)
set_source_files_properties(qml/PlaylistPanel.qml PROPERTIES QT_RESOURCE_ALIAS PlaylistPanel.qml)

# ---------------------------------------------------------------------------
# Application icon: a single multi-size assets/gem-player.ico (16/32/48/256)
# is embedded into the executable through a generated .rc file. The .rc is
# configured with an ABSOLUTE, forward-slash path so windres can always find
# the icon regardless of its working directory.
# ---------------------------------------------------------------------------
if(WIN32)
    set(GEMPLAYER_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/gem-player.ico")
    if(NOT EXISTS "${GEMPLAYER_ICON}")
        message(FATAL_ERROR "Application icon not found: ${GEMPLAYER_ICON}")
    endif()

    # Re-run configure (and therefore windres) whenever the icon or the .rc
    # template changes.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${GEMPLAYER_ICON}"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/gem_player_icon.rc.in")

    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/src/gem_player_icon.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/gem_player_icon.rc"
        @ONLY
    )

    find_program(WINDRES_EXECUTABLE NAMES windres
        HINTS "$ENV{MINGW_PREFIX}/bin" "C:/msys64/ucrt64/bin")
    if(WINDRES_EXECUTABLE)
        set(GEMPLAYER_ICON_RES "${CMAKE_CURRENT_BINARY_DIR}/gem_player_icon.o")
        execute_process(
            COMMAND "${WINDRES_EXECUTABLE}" --output-format=coff
                    -i "${CMAKE_CURRENT_BINARY_DIR}/gem_player_icon.rc"
                    -o "${GEMPLAYER_ICON_RES}"
            RESULT_VARIABLE _windres_rc
            OUTPUT_VARIABLE _windres_out
            ERROR_VARIABLE _windres_err
        )
        if(NOT _windres_rc EQUAL 0)
            message(FATAL_ERROR "windres failed (${_windres_rc}): ${_windres_err}")
        endif()
        message(STATUS "Embedded application icon: ${GEMPLAYER_ICON}")
    else()
        message(WARNING "windres not found; building without the application icon")
    endif()
endif()

qt_add_executable(GemPlayer WIN32
    src/main.cpp
    src/mpvcore.cpp
    src/playercontroller.cpp
    src/mpvvideoitem.cpp
)

# Embed the compiled Windows resource (multi-size icon) into the executable
if(WIN32 AND GEMPLAYER_ICON_RES AND EXISTS "${GEMPLAYER_ICON_RES}")
    target_link_libraries(GemPlayer PRIVATE "${GEMPLAYER_ICON_RES}")
endif()

qt_add_qml_module(GemPlayer
    URI GemPlayer
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml"
    QML_FILES
        qml/Main.qml
        qml/PillButton.qml
        qml/PlayPauseButton.qml
        qml/HudSlider.qml
        qml/MuteButton.qml
        qml/SpeedSelector.qml
        qml/MenuOverlay.qml
        qml/TrackSelector.qml
        qml/ToolButton.qml
        qml/PlaylistPanel.qml
    SOURCES
        src/playercontroller.h
        src/mpvvideoitem.h
)

# ---------------------------------------------------------------------------
# Runtime assets. The Windows .rc icon only supplies the file icon; Qt needs
# its own QIcon for the title bar and the taskbar. Embedding the icon in the
# Qt resource system makes it available identically from build/ and deploy/.
# ---------------------------------------------------------------------------
qt_add_resources(GemPlayer "gemplayer_assets"
    PREFIX "/"
    FILES
        assets/gem-player.ico
        assets/icon.png
)

target_include_directories(GemPlayer PRIVATE src)

target_compile_options(GemPlayer PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
)

target_link_libraries(GemPlayer PRIVATE
    Qt6::Quick
    Qt6::Qml
    Qt6::OpenGL
    PkgConfig::MPV
)

if(WIN32)
    # SetCurrentProcessExplicitAppUserModelID (taskbar identity/icon).
    target_link_libraries(GemPlayer PRIVATE shell32)
endif()

# Make the executable runnable directly from the build directory by putting
# the mpv runtime next to it. Qt's own DLLs are resolved from the MSYS2 UCRT64
# environment when PATH is set; the `deploy` target below builds a fully
# self-contained copy in build/deploy. Windows-only: on Linux the system
# Qt/mpv packages provide the runtime.
if(WIN32)
    pkg_get_variable(MPV_LIBDIR mpv libdir)
    find_file(MPV_RUNTIME_DLL
        NAMES libmpv-2.dll mpv-2.dll
        HINTS "${MPV_LIBDIR}" "${MPV_LIBDIR}/../bin"
    )
    if(MPV_RUNTIME_DLL)
        add_custom_command(TARGET GemPlayer POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${MPV_RUNTIME_DLL}" "$<TARGET_FILE_DIR:GemPlayer>"
            COMMENT "Copying libmpv runtime next to GemPlayer"
        )
    else()
        message(WARNING "libmpv runtime DLL not found; copy libmpv-2.dll manually next to the executable.")
    endif()
endif()

# ---------------------------------------------------------------------------
# Deploy target: builds a self-contained copy of the player in build/deploy.
#   * windeployqt collects the Qt runtime, platform plugins and QML modules.
#   * libmpv-2.dll and every transitive MSYS2/UCRT64 dependency (resolved with
#     ldd) are copied next to the executable as well.
# Windows-only.
# ---------------------------------------------------------------------------
if(WIN32)
    get_filename_component(GEMPLAYER_MSYS2_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    if(NOT EXISTS "${GEMPLAYER_MSYS2_BIN}/libmpv-2.dll")
        set(GEMPLAYER_MSYS2_BIN "C:/msys64/ucrt64/bin")
    endif()
    set(GEMPLAYER_MSYS2_ROOT "${GEMPLAYER_MSYS2_BIN}")
    string(REPLACE "/ucrt64/bin" "/usr/bin" GEMPLAYER_MSYS2_USR_BIN "${GEMPLAYER_MSYS2_BIN}")

    find_program(WINDEPLOYQT_EXECUTABLE NAMES windeployqt6 windeployqt
        HINTS "${GEMPLAYER_MSYS2_BIN}")
    find_program(MSYS2_LDD_EXECUTABLE NAMES ldd
        HINTS "${GEMPLAYER_MSYS2_USR_BIN}" "C:/msys64/usr/bin")

    set(GEMPLAYER_DEPLOY_DIR "${CMAKE_BINARY_DIR}/deploy")

    add_custom_target(deploy
        COMMAND "${CMAKE_COMMAND}"
            "-DEXE=$<TARGET_FILE:GemPlayer>"
            "-DDEPLOY_DIR=${GEMPLAYER_DEPLOY_DIR}"
            "-DMSYS2_BIN=${GEMPLAYER_MSYS2_BIN}"
            "-DLDD_EXE=${MSYS2_LDD_EXECUTABLE}"
            "-DWINDEPLOYQT=${WINDEPLOYQT_EXECUTABLE}"
            "-DQMLDIR=${CMAKE_CURRENT_SOURCE_DIR}/qml"
            "-DMPV_DLL=${MPV_RUNTIME_DLL}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/DeployDependencies.cmake"
        DEPENDS GemPlayer
        COMMENT "Deploying GemPlayer runtime to ${GEMPLAYER_DEPLOY_DIR}"
        VERBATIM
    )
endif()

# ---------------------------------------------------------------------------
# Install rules (Linux): executable + .desktop entry + icons so the player
# shows up in application launchers after `cmake --install build`.
# ---------------------------------------------------------------------------
if(UNIX)
    install(TARGETS GemPlayer RUNTIME DESTINATION bin)

    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/io.github.each8250.GemPlayer.desktop"
        "${CMAKE_CURRENT_BINARY_DIR}/io.github.each8250.GemPlayer.desktop"
    )
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/io.github.each8250.GemPlayer.desktop"
            DESTINATION share/applications)

    foreach(size 64 128 256 512)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/io.github.each8250.GemPlayer-${size}.png"
                DESTINATION share/icons/hicolor/${size}x${size}/apps
                RENAME io.github.each8250.GemPlayer.png)
    endforeach()
endif()
