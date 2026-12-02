# Regression guard for M0040/M0044: the defective left sidebar was deleted,
# not hidden. Reintroducing any of its symbols must fail CTest.
if(NOT DEFINED NORT_ROOT)
  message(FATAL_ERROR "NORT_ROOT is required")
endif()

set(sources
  src/native_shell.h
  src/native_shell.cpp
  src/cef_host.cpp
  src/main_menu.cpp
  src/main_menu.h
  src/liquid_tokens.h
)
set(forbidden
  NortSidebar
  CreateSidebar
  SidebarProc
  DrawSidebar
  LayoutSidebar
  SetSidebarVisible
  ToggleSidebar
  SetSidebarPosition
  sidebar_visible
  sidebar_width
  kSidebar
)

foreach(source IN LISTS sources)
  set(path "${NORT_ROOT}/${source}")
  if(EXISTS "${path}")
    file(READ "${path}" text)
    foreach(symbol IN LISTS forbidden)
      string(FIND "${text}" "${symbol}" found)
      if(NOT found EQUAL -1)
        message(FATAL_ERROR "${source} still references removed symbol '${symbol}'")
      endif()
    endforeach()
  endif()
endforeach()

message(STATUS "no_sidebar: ok")
