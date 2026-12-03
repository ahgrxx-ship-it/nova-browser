cmake_minimum_required(VERSION 3.21)
set(CMAKE_CONFIGURATION_TYPES Release CACHE STRING "CEF configurations" FORCE)
set(CMAKE_BUILD_TYPE Release CACHE STRING "CEF configuration" FORCE)
project(nort_cef_spike LANGUAGES C CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Use a Windows x64 MSVC toolchain")
endif()
if(NOT IS_DIRECTORY "${CEF_ROOT}/cmake")
  message(FATAL_ERROR "Set CEF_ROOT to the pinned Windows x64 binary distribution")
endif()

file(TO_CMAKE_PATH "${CEF_ROOT}" CEF_ROOT)
list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)
if(NOT USE_SANDBOX)
  message(FATAL_ERROR "This target requires the CEF sandbox")
endif()
add_subdirectory("${CEF_LIBCEF_DLL_WRAPPER_PATH}" libcef_dll_wrapper)
ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")

find_program(CARGO_EXECUTABLE cargo REQUIRED)
set(policy_manifest "${CMAKE_CURRENT_SOURCE_DIR}/policy/Cargo.toml")
set(rust_target "${CMAKE_CURRENT_BINARY_DIR}/rust-target")
set(policy_lib "${rust_target}/x86_64-pc-windows-msvc/release/nort_spike_policy.lib")
add_custom_target(nort_policy
  COMMAND "${CMAKE_COMMAND}" -E env "RUSTFLAGS=-C target-feature=+crt-static"
    "${CARGO_EXECUTABLE}" build --locked --release
    --target x86_64-pc-windows-msvc --manifest-path "${policy_manifest}"
    --target-dir "${rust_target}"
  BYPRODUCTS "${policy_lib}"
  VERBATIM)

set(CEF_TARGET_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/package")
set(nort_resources "${CMAKE_CURRENT_SOURCE_DIR}/resources")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${nort_resources}/new_tab.html" "${nort_resources}/compass.svg" "${nort_resources}/home.js")
file(READ "${nort_resources}/home.js" NORT_HOME_SCRIPT)
file(READ "${nort_resources}/new_tab.html" NORT_NEW_TAB_TEMPLATE)
file(READ "${nort_resources}/compass.svg" NORT_COMPASS)
string(CONFIGURE "${NORT_NEW_TAB_TEMPLATE}" NORT_NEW_TAB_HTML @ONLY)
string(REPLACE "action=\"https://duckduckgo.com/\"" "action=\"https://www.google.com/search\"" NORT_GOOGLE_TAB_HTML "${NORT_NEW_TAB_HTML}")
string(REPLACE "<html lang=\"en\">" "<html lang=\"es\">" NORT_ES_TAB_HTML "${NORT_NEW_TAB_HTML}")
string(REPLACE "<html lang=\"en\">" "<html lang=\"es\">" NORT_ES_GOOGLE_TAB_HTML "${NORT_GOOGLE_TAB_HTML}")
configure_file(resources/new_tab.h.in "${CMAKE_CURRENT_BINARY_DIR}/new_tab_html.h" @ONLY)
# M0021/A2: interprocedural optimization for the C++ shell (the C++ analogue
# of Rust thin LTO). Measured A/B; reverted here only if the measurement
# shows a regression.
include(CheckIPOSupported)
check_ipo_supported(RESULT nort_ipo_ok OUTPUT nort_ipo_msg)
if(nort_ipo_ok)
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
else()
  message(WARNING "IPO/LTCG unavailable: ${nort_ipo_msg}")
endif()

# The build stamps the commit it was made from into the binary, so "About NORT"
# can never describe a different build than the one on screen. Configure-time is
# enough: a new commit means a new configure, which is how the build is driven.
execute_process(COMMAND git rev-parse --short HEAD
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  OUTPUT_VARIABLE NORT_BUILD_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET RESULT_VARIABLE nort_commit_result)
if(NOT nort_commit_result EQUAL 0 OR NORT_BUILD_COMMIT STREQUAL "")
  set(NORT_BUILD_COMMIT "unknown")
endif()
execute_process(COMMAND git rev-parse --abbrev-ref HEAD
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  OUTPUT_VARIABLE NORT_BUILD_BRANCH OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET)
string(TIMESTAMP NORT_BUILD_TIME "%Y-%m-%d %H:%M" UTC)
message(STATUS "NORT build: ${NORT_BUILD_BRANCH} @ ${NORT_BUILD_COMMIT} (${NORT_BUILD_TIME} UTC)")

add_library(nort-spike SHARED src/cef_host.cpp src/cef_page_commands.cpp src/native_shell.cpp src/site_icons.cpp src/tab_manager.cpp src/find_bar.cpp
  src/temporary_profile.cpp src/browser_data.cpp src/profiles.cpp src/package_access.cpp src/bookmark_import.cpp
  src/extension_folders.cpp src/text_prompt.cpp
  src/download_manager.cpp src/feather_engine.cpp src/trace_probe.cpp src/library_panel.cpp src/main_menu.cpp src/link_context_menu.cpp
  src/privacy_panel.cpp src/liquid_paint.cpp src/liquid_material.cpp src/monochrome_tab.cpp src/monochrome_motion.cpp src/monochrome_control.cpp resources/main_menu.rc resources/library.rc resources/downloads.rc resources/profiles.rc resources/feather.rc resources/privacy.rc resources/prompt.rc)
SET_LIBRARY_TARGET_PROPERTIES(nort-spike)
target_compile_features(nort-spike PRIVATE cxx_std_20)
set_target_properties(nort-spike PROPERTIES
  OUTPUT_NAME NORT RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CEF_TARGET_OUT_DIR}")
target_compile_definitions(nort-spike PRIVATE NOMINMAX
  NORT_BUILD_COMMIT=L"${NORT_BUILD_COMMIT}"
  NORT_BUILD_BRANCH=L"${NORT_BUILD_BRANCH}"
  NORT_BUILD_TIME=L"${NORT_BUILD_TIME}")
target_include_directories(nort-spike PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
add_dependencies(nort-spike nort_policy libcef_dll_wrapper)
target_link_libraries(nort-spike PRIVATE
  libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS} "${policy_lib}"
  psapi userenv ntdll dbghelp synchronization ole32 dwmapi d2d1 shell32 uuid comdlg32 advapi32 uxtheme)

find_program(POWERSHELL_EXECUTABLE NAMES pwsh powershell.exe REQUIRED)
set(nort_executable "${CEF_TARGET_OUT_DIR}/NORT.exe")
set(nort_icon "${nort_resources}/nort.ico")
set(nort_icon_script "${nort_resources}/set-bootstrap-icon.ps1")
add_custom_command(
  OUTPUT "${nort_executable}"
  COMMAND "${CMAKE_COMMAND}" -E copy "${CEF_BINARY_DIR}/bootstrap.exe" "${nort_executable}"
  COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass -File "${nort_icon_script}"
    -Executable "${nort_executable}" -Icon "${nort_icon}"
  DEPENDS nort-spike "${CEF_BINARY_DIR}/bootstrap.exe" "${nort_icon}" "${nort_icon_script}"
  VERBATIM)
add_custom_target(nort_bootstrap ALL DEPENDS "${nort_executable}")
COPY_FILES(nort-spike "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_FILES(nort-spike "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_SINGLE_FILE(nort-spike "${CEF_ROOT}/LICENSE.txt" "${CEF_TARGET_OUT_DIR}/CEF-LICENSE.txt")
COPY_SINGLE_FILE(nort-spike "${CEF_ROOT}/CREDITS.html" "${CEF_TARGET_OUT_DIR}/CEF-CREDITS.html")
SET_LPAC_ACLS(nort-spike)

add_executable(nort-profile-cleaner src/profile_cleaner_main.cpp src/temporary_profile.cpp)
target_compile_features(nort-profile-cleaner PRIVATE cxx_std_20)
target_link_libraries(nort-profile-cleaner PRIVATE ntdll ole32)
set_target_properties(nort-profile-cleaner PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CEF_TARGET_OUT_DIR}"
  MSVC_RUNTIME_LIBRARY MultiThreaded)

enable_testing()
add_executable(page_commands_test tests/page_commands_test.cpp)
target_compile_features(page_commands_test PRIVATE cxx_std_20)
target_include_directories(page_commands_test PRIVATE src)
add_test(NAME page_commands COMMAND page_commands_test)
add_executable(temporary_profile_test tests/temporary_profile_test.cpp src/temporary_profile.cpp)
target_compile_features(temporary_profile_test PRIVATE cxx_std_20)
target_include_directories(temporary_profile_test PRIVATE src)
target_link_libraries(temporary_profile_test PRIVATE ntdll ole32)
add_test(NAME temporary_profile COMMAND temporary_profile_test)
set_tests_properties(temporary_profile PROPERTIES TIMEOUT 15)

add_executable(tab_manager_test tests/tab_manager_test.cpp src/tab_manager.cpp)
target_compile_features(tab_manager_test PRIVATE cxx_std_20)
target_include_directories(tab_manager_test PRIVATE src)
add_test(NAME tab_manager COMMAND tab_manager_test)
set_tests_properties(tab_manager PROPERTIES TIMEOUT 15)

add_executable(host_key_test tests/host_key_test.cpp)
target_compile_features(host_key_test PRIVATE cxx_std_20)
target_include_directories(host_key_test PRIVATE src)
add_test(NAME host_key COMMAND host_key_test)
set_tests_properties(host_key PROPERTIES TIMEOUT 15)

# SaveSession must skip unchanged events without missing a persisted change.
add_executable(session_shape_test tests/session_shape_test.cpp src/tab_manager.cpp)
target_compile_features(session_shape_test PRIVATE cxx_std_20)
target_include_directories(session_shape_test PRIVATE src)
add_test(NAME session_shape COMMAND session_shape_test)
set_tests_properties(session_shape PROPERTIES TIMEOUT 30)

# SESSION-REVIEW-01: complement session_shape_test with the mutation and cost
# cases it does not cover (reorder, workspace seeds, group color, sanitized URL,
# UTF16 title, Capture cost and retained shadow memory).
add_executable(session_shape_regression_test tests/session_shape_regression_test.cpp src/tab_manager.cpp)
target_compile_features(session_shape_regression_test PRIVATE cxx_std_20)
target_include_directories(session_shape_regression_test PRIVATE src)
add_test(NAME session_shape_regression COMMAND session_shape_regression_test)
set_tests_properties(session_shape_regression PROPERTIES TIMEOUT 30)

add_executable(tab_strip_plan_test tests/tab_strip_plan_test.cpp)
target_compile_features(tab_strip_plan_test PRIVATE cxx_std_20)
target_include_directories(tab_strip_plan_test PRIVATE src)
add_test(NAME tab_strip_plan COMMAND tab_strip_plan_test)
set_tests_properties(tab_strip_plan PROPERTIES TIMEOUT 15)

add_executable(zoom_cache_test tests/zoom_cache_test.cpp)
target_compile_features(zoom_cache_test PRIVATE cxx_std_20)
target_include_directories(zoom_cache_test PRIVATE src)
add_test(NAME zoom_cache COMMAND zoom_cache_test)

add_executable(monochrome_tokens_test tests/monochrome_tokens_test.cpp)
target_include_directories(monochrome_tokens_test PRIVATE src)
add_test(NAME monochrome_tokens COMMAND monochrome_tokens_test)
set_tests_properties(zoom_cache PROPERTIES TIMEOUT 15)

# M0071 GENESIS: the link click model and the link menu are pure functions.
add_executable(link_menu_test tests/link_menu_test.cpp)
target_compile_features(link_menu_test PRIVATE cxx_std_20)
target_include_directories(link_menu_test PRIVATE src)
add_test(NAME link_menu COMMAND link_menu_test)
set_tests_properties(link_menu PROPERTIES TIMEOUT 15)

# M0088 MONOCHROME EXPERIENCE: the tab strip's geometry, palette and hit rules.
add_executable(monochrome_tab_test tests/monochrome_tab_test.cpp src/monochrome_tab.cpp)
target_compile_features(monochrome_tab_test PRIVATE cxx_std_20)
target_include_directories(monochrome_tab_test PRIVATE src)
target_link_libraries(monochrome_tab_test PRIVATE user32)
add_test(NAME monochrome_tab COMMAND monochrome_tab_test)
set_tests_properties(monochrome_tab PROPERTIES TIMEOUT 15)

# M0088 MONOCHROME: the strip's motion tokens, curves and reorder shifts.
add_executable(monochrome_motion_test tests/monochrome_motion_test.cpp src/monochrome_motion.cpp)
target_compile_features(monochrome_motion_test PRIVATE cxx_std_20)
target_include_directories(monochrome_motion_test PRIVATE src)
target_link_libraries(monochrome_motion_test PRIVATE user32)
add_test(NAME monochrome_motion COMMAND monochrome_motion_test)
set_tests_properties(monochrome_motion PROPERTIES TIMEOUT 15)

add_executable(monochrome_control_test tests/monochrome_control_test.cpp
               src/monochrome_control.cpp src/liquid_paint.cpp)
target_compile_features(monochrome_control_test PRIVATE cxx_std_20)
target_include_directories(monochrome_control_test PRIVATE src)
target_link_libraries(monochrome_control_test PRIVATE user32 d2d1 dwrite ole32)
add_test(NAME monochrome_control COMMAND monochrome_control_test)
set_tests_properties(monochrome_control PROPERTIES TIMEOUT 15)

add_executable(extension_folders_test tests/extension_folders_test.cpp src/extension_folders.cpp)
target_compile_features(extension_folders_test PRIVATE cxx_std_20)
target_include_directories(extension_folders_test PRIVATE src)
add_test(NAME extension_folders COMMAND extension_folders_test)
set_tests_properties(extension_folders PROPERTIES TIMEOUT 15)

add_executable(menu_layout_test tests/menu_layout_test.cpp)
target_compile_features(menu_layout_test PRIVATE cxx_std_20)
target_include_directories(menu_layout_test PRIVATE src)
add_test(NAME menu_layout COMMAND menu_layout_test)
set_tests_properties(menu_layout PROPERTIES TIMEOUT 15)

# A blocked permission must refuse a mixed prompt instead of delegating it.
add_executable(permission_policy_test tests/permission_policy_test.cpp)
target_compile_features(permission_policy_test PRIVATE cxx_std_20)
target_include_directories(permission_policy_test PRIVATE src)
add_test(NAME permission_policy COMMAND permission_policy_test)
set_tests_properties(permission_policy PROPERTIES TIMEOUT 15)

find_program(PYTHON_EXECUTABLE NAMES python3 python)
if(PYTHON_EXECUTABLE)
  add_test(NAME cpu_tree_accounting
    COMMAND "${PYTHON_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cpu_tree_accounting.py")
  set_tests_properties(cpu_tree_accounting PROPERTIES TIMEOUT 20)
  add_test(NAME ffi_operations
    COMMAND "${PYTHON_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ffi_operations_test.py"
      "${CMAKE_CURRENT_SOURCE_DIR}")
  set_tests_properties(ffi_operations PROPERTIES TIMEOUT 15)
  add_test(NAME privacy_panel_contract
    COMMAND "${PYTHON_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/privacy_panel_contract_test.py"
      "${CMAKE_CURRENT_SOURCE_DIR}")
  set_tests_properties(privacy_panel_contract PROPERTIES TIMEOUT 15)
endif()

find_program(NODE_EXECUTABLE NAMES node)
if(NODE_EXECUTABLE)
  add_test(NAME home_settings
    COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/home_settings_test.mjs")
  set_tests_properties(home_settings PROPERTIES TIMEOUT 15)
endif()

# The sidebar was removed in M0040; its symbols must never return.
add_test(NAME no_sidebar COMMAND "${CMAKE_COMMAND}"
  -DNORT_ROOT=${CMAKE_CURRENT_SOURCE_DIR} -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/no_sidebar.cmake")
set_tests_properties(no_sidebar PROPERTIES TIMEOUT 15)

# Local wallpapers are data: URLs; the Home CSP must allow them.
add_test(NAME home_csp COMMAND "${CMAKE_COMMAND}"
  -DNORT_ROOT=${CMAKE_CURRENT_SOURCE_DIR} -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/home_csp.cmake")
set_tests_properties(home_csp PROPERTIES TIMEOUT 15)

add_executable(tab_manager_perf_test tests/tab_manager_perf_test.cpp src/tab_manager.cpp)
target_compile_features(tab_manager_perf_test PRIVATE cxx_std_20)
target_include_directories(tab_manager_perf_test PRIVATE src)
add_test(NAME tab_manager_perf COMMAND tab_manager_perf_test)
set_tests_properties(tab_manager_perf PROPERTIES TIMEOUT 30)

add_executable(nort-connected WIN32 src/connected_main.cpp resources/connected.rc)
target_compile_features(nort-connected PRIVATE cxx_std_20)
target_include_directories(nort-connected PRIVATE resources)
target_link_libraries(nort-connected PRIVATE user32)
set_target_properties(nort-connected PROPERTIES OUTPUT_NAME NORT-Connected
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CEF_TARGET_OUT_DIR}" MSVC_RUNTIME_LIBRARY MultiThreaded)

# Security prototype only; deliberately absent from the browser and page APIs.
add_executable(credential_vault_test tests/credential_vault_test.cpp src/credential_vault.cpp)
target_compile_features(credential_vault_test PRIVATE cxx_std_20)
target_include_directories(credential_vault_test PRIVATE src)
target_compile_definitions(credential_vault_test PRIVATE NOMINMAX)
target_link_libraries(credential_vault_test PRIVATE crypt32 winhttp)
add_test(NAME credential_vault COMMAND credential_vault_test)
set_tests_properties(credential_vault PROPERTIES TIMEOUT 15)

add_executable(package_members_test tests/package_members_test.cpp)
target_compile_features(package_members_test PRIVATE cxx_std_20)
target_link_libraries(package_members_test PRIVATE advapi32)
add_test(NAME package_members COMMAND package_members_test)
set_tests_properties(package_members PROPERTIES TIMEOUT 15)
