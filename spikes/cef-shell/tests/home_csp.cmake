# A local wallpaper is stored as a data: URL. Without img-src data: the Home
# CSP (default-src 'none') blocks both the preview and the page background.
if(NOT DEFINED NORT_ROOT)
  message(FATAL_ERROR "NORT_ROOT is required")
endif()

file(READ "${NORT_ROOT}/src/cef_host.cpp" host)
string(FIND "${host}" "img-src 'self' data:" images)
if(images EQUAL -1)
  message(FATAL_ERROR "Home CSP must allow img-src 'self' data: for local wallpapers")
endif()
string(FIND "${host}" "form-action https://duckduckgo.com https://www.google.com" forms)
if(forms EQUAL -1)
  message(FATAL_ERROR "Home CSP must keep the search form action allowlist")
endif()

file(READ "${NORT_ROOT}/resources/home.js" script)
string(FIND "${script}" "DATA_IMAGE.test(value)" data_guard)
if(data_guard EQUAL -1)
  message(FATAL_ERROR "home.js must validate wallpapers as encoded image data")
endif()

message(STATUS "home_csp: ok")
