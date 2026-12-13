# ----------------------------------------------------------------------------
# cmake/DeployDependencies.cmake
# ----------------------------------------------------------------------------
# Executed as a script (cmake -P) by the `deploy` target. It builds a
# self-contained copy of GemPlayer in DEPLOY_DIR:
#
#   1. copies GemPlayer.exe and libmpv-2.dll
#   2. runs windeployqt (Qt runtime, platform plugins, QML modules)
#   3. resolves every transitive MSYS2/UCRT64 DLL dependency with ldd and
#      copies it next to the executable
#
# Required -D inputs: EXE, DEPLOY_DIR, MSYS2_BIN, LDD_EXE, WINDEPLOYQT,
# QMLDIR, MPV_DLL.
# ----------------------------------------------------------------------------

foreach(_var IN ITEMS EXE DEPLOY_DIR MSYS2_BIN LDD_EXE WINDEPLOYQT QMLDIR MPV_DLL)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "DeployDependencies: missing required variable ${_var}")
    endif()
endforeach()

if(NOT EXISTS "${EXE}")
    message(FATAL_ERROR "DeployDependencies: executable not found: ${EXE}")
endif()

file(MAKE_DIRECTORY "${DEPLOY_DIR}")

get_filename_component(_exe_name "${EXE}" NAME)
set(_deploy_exe "${DEPLOY_DIR}/${_exe_name}")

# 1. Executable + libmpv ------------------------------------------------------
message(STATUS "[deploy] Copying executable: ${_exe_name}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${EXE}" "${_deploy_exe}"
    RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "DeployDependencies: failed to copy the executable")
endif()

if(EXISTS "${MPV_DLL}")
    message(STATUS "[deploy] Copying libmpv runtime")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${MPV_DLL}" "${DEPLOY_DIR}/"
        RESULT_VARIABLE _rc)
    if(NOT _rc EQUAL 0)
        message(WARNING "DeployDependencies: failed to copy libmpv runtime")
    endif()
else()
    message(WARNING "DeployDependencies: libmpv runtime not found (${MPV_DLL})")
endif()

# 2. windeployqt --------------------------------------------------------------
get_filename_component(_qt_bin "${WINDEPLOYQT}" DIRECTORY)
if(EXISTS "${WINDEPLOYQT}")
    message(STATUS "[deploy] Running windeployqt")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "PATH=${_qt_bin};${MSYS2_BIN};$ENV{PATH}"
                "${WINDEPLOYQT}" --qmldir "${QMLDIR}" --no-translations "${_deploy_exe}"
        RESULT_VARIABLE _rc
        OUTPUT_VARIABLE _wdq_out
        ERROR_VARIABLE _wdq_err)
    if(NOT _wdq_out STREQUAL "")
        message(STATUS "${_wdq_out}")
    endif()
    if(_rc EQUAL 0)
        message(STATUS "[deploy] windeployqt finished successfully")
    else()
        message(WARNING "[deploy] windeployqt returned ${_rc}:\n${_wdq_err}")
    endif()
else()
    message(WARNING "[deploy] windeployqt not found, skipping Qt deployment")
endif()

# 3. MSYS2/UCRT64 runtime DLLs via ldd ---------------------------------------
if(EXISTS "${LDD_EXE}")
    set(_ldd_targets "${_deploy_exe}")
    if(EXISTS "${DEPLOY_DIR}/libmpv-2.dll")
        list(APPEND _ldd_targets "${DEPLOY_DIR}/libmpv-2.dll")
    endif()

    set(_runtime_dlls "")
    foreach(_target IN LISTS _ldd_targets)
        execute_process(
            COMMAND "${CMAKE_COMMAND}" -E env "PATH=${DEPLOY_DIR};${MSYS2_BIN};$ENV{PATH}"
                    "${LDD_EXE}" "${_target}"
            OUTPUT_VARIABLE _ldd_out
            ERROR_VARIABLE _ldd_err
            RESULT_VARIABLE _rc)
        if(NOT _rc EQUAL 0)
            message(WARNING "[deploy] ldd failed for ${_target}: ${_ldd_err}")
        endif()
        string(REPLACE "\r" "" _ldd_out "${_ldd_out}")
        string(REPLACE "\n" ";" _ldd_lines "${_ldd_out}")
        foreach(_line IN LISTS _ldd_lines)
            # ldd either resolves an MSYS2 DLL from ${MSYS2_BIN} or, on an
            # incremental deploy, from the already populated DEPLOY_DIR.
            # Collect every DLL basename; system DLLs are filtered out later
            # by the EXISTS check against MSYS2_BIN.
            if(_line MATCHES "([A-Za-z0-9_.+-]+\\.dll)")
                list(APPEND _runtime_dlls "${CMAKE_MATCH_1}")
            endif()
        endforeach()
    endforeach()
    list(REMOVE_DUPLICATES _runtime_dlls)

    set(_copied 0)
    foreach(_dll IN LISTS _runtime_dlls)
        set(_src "${MSYS2_BIN}/${_dll}")
        if(EXISTS "${_src}")
            execute_process(
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_src}" "${DEPLOY_DIR}/"
                RESULT_VARIABLE _rc)
            if(_rc EQUAL 0)
                math(EXPR _copied "${_copied} + 1")
            else()
                message(WARNING "[deploy] failed to copy ${_dll}")
            endif()
        endif()
    endforeach()
    message(STATUS "[deploy] Copied ${_copied} MSYS2/UCRT64 runtime DLLs")
else()
    message(WARNING "[deploy] ldd not found, skipping MSYS2 runtime resolution")
endif()

message(STATUS "[deploy] Done. Run: ${_deploy_exe}")
