cmake_minimum_required(VERSION 3.28...3.30)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/common/bootstrap.cmake" NO_POLICY_SCOPE)

project(${_name} VERSION ${_version})

option(ENABLE_FRONTEND_API "Use obs-frontend-api for UI functionality" ON)
option(ENABLE_QT "Use Qt functionality" ON)
if(NOT ENABLE_FRONTEND_API OR NOT ENABLE_QT)
  message(FATAL_ERROR "Playlister needs the OBS frontend API and Qt 6 (the Playlist dock, REQUIREMENTS R-DOCK-2)")
endif()
option(OBS_PLAYLISTER_BUILD_TESTS "Build the CTest suite" ON)

include(compilerconfig)
include(defaults)
include(helpers)

add_library(${CMAKE_PROJECT_NAME} MODULE)

find_package(libobs REQUIRED)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::libobs)
if(WIN32)
  # remote lists are fetched with WinHTTP, part of Windows: no new DLLs ship (R-REM-5); Help opens the browser with
  # ShellExecuteW (shell32, also part of Windows)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE winhttp shell32)
else()
  # remote lists are fetched with the system libcurl, which OBS itself links on Linux (R-LNX-6) and which every Mac has
  # in /usr/lib (R-MAC-1): no new libraries ship
  find_package(CURL REQUIRED)
  find_package(Threads REQUIRED)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE CURL::libcurl Threads::Threads)
endif()
if(OS_MACOS)
  # FSEvents (CoreServices) watches folders and CoreFoundation folds keys (R-MAC-2, R-MAC-4)
  find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
  find_library(CORESERVICES_FRAMEWORK CoreServices REQUIRED)
  set(_playlister_macos_frameworks "${COREFOUNDATION_FRAMEWORK}" "${CORESERVICES_FRAMEWORK}")
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE ${_playlister_macos_frameworks})
endif()

if(ENABLE_FRONTEND_API)
  find_package(obs-frontend-api REQUIRED)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::obs-frontend-api)
endif()

if(ENABLE_QT)
  find_package(Qt6 COMPONENTS Widgets Gui Core REQUIRED)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
  # the plugin uses Q_SIGNALS, Q_SLOTS and Q_EMIT (R-DOCK-2)
  target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE QT_NO_KEYWORDS)
  target_compile_options(
    ${CMAKE_PROJECT_NAME}
    PRIVATE $<$<C_COMPILER_ID:Clang,AppleClang>:-Wno-quoted-include-in-framework-header -Wno-comma>
  )
  set_target_properties(
    ${CMAKE_PROJECT_NAME}
    PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON
  )
endif()

target_sources(
  ${CMAKE_PROJECT_NAME}
  PRIVATE
    src/plugin-main.c
    src/playlist.h
    src/obs/playlister-source.h
    src/obs/vendor.h
    src/obs/vendor.c
    src/obs/dock-feed.h
    src/ui/console-frame.hpp
    src/ui/console-frame.cpp
    src/ui/dock-theme.hpp
    src/ui/playlist-dock-view.hpp
    src/ui/playlist-dock-view.cpp
    src/ui/playlist-dock.h
    src/ui/playlist-dock.cpp
    src/ui/update-menu.h
    src/ui/update-menu.cpp
    src/obs/help-url.h
    src/obs/help-url.c
    src/obs/help-open.h
    src/obs/help-open.c
    src/obs/help-button.h
    src/obs/help-button.c
    src/obs/update-check.h
    src/obs/update-check.c
    src/obs/updater.h
    src/obs/updater.c
    src/obs/playlister-source.c
    src/obs/player.h
    src/obs/player.c
    src/shuffler.h
    src/shuffler.c
    src/core/audio-queue.h
    src/core/audio-queue.c
    src/core/child-settings.h
    src/core/child-settings.c
    src/core/command-queue.h
    src/core/command-queue.c
    src/core/dock-model.h
    src/core/dock-model.c
    src/core/entry.h
    src/core/entry-list.c
    src/core/filter.h
    src/core/filter.c
    src/core/folder-state.h
    src/core/folder-state.c
    src/core/frame-hold.h
    src/core/frame-hold.c
    src/core/keys.h
    src/core/keys.c
    src/core/list-parse.h
    src/core/list-parse.c
    src/core/load-tracker.h
    src/core/load-tracker.c
    src/core/merge.h
    src/core/merge.c
    src/core/modes.h
    src/core/modes.c
    src/core/natural.h
    src/core/natural.c
    src/core/parse-m3u.h
    src/core/parse-m3u.c
    src/core/parse-pls.h
    src/core/parse-pls.c
    src/core/random.h
    src/core/random.c
    src/core/retry.h
    src/core/retry.c
    src/core/row-kind.h
    src/core/row-kind.c
    src/core/sort.h
    src/core/sort.c
    src/core/source-size.h
    src/core/source-size.c
    src/core/standstill.h
    src/core/standstill.c
    src/core/startup.h
    src/core/startup.c
    src/core/subfolder-failures.h
    src/core/subfolder-failures.c
    src/core/text.h
    src/core/text.c
    src/core/url.h
    src/core/url.c
    src/core/version.h
    src/core/version.c
    src/providers/fetch.h
    src/providers/fold-key.h
    src/providers/os.h
    src/providers/provider-kinds.h
    src/providers/provider-list.c
    src/providers/provider.h
    src/providers/provider.c
    src/providers/provider-folder.c
    src/providers/folder-os.h
    src/providers/publication.h
    src/providers/publication.c
)
# operating-system calls, one file per platform (R-LNX-2, R-MAC-2); os-posix.c and fetch-curl.c serve Linux and macOS
if(WIN32)
  target_sources(
    ${CMAKE_PROJECT_NAME}
    PRIVATE
      src/providers/fetch-winhttp.c
      src/providers/fold-key-win.c
      src/providers/folder-os-win.c
      src/providers/os-win.c
  )
elseif(OS_MACOS)
  target_sources(
    ${CMAKE_PROJECT_NAME}
    PRIVATE
      src/providers/fetch-curl.c
      src/providers/fold-key-mac.c
      src/providers/folder-os-mac.c
      src/providers/os-posix.c
  )
else()
  target_sources(
    ${CMAKE_PROJECT_NAME}
    PRIVATE
      src/providers/fetch-curl.c
      src/providers/fold-key-linux.c
      src/providers/folder-os-linux.c
      src/providers/os-posix.c
  )
endif()
# sources in src/obs/ include the shared headers by their path under src/ (core/..., shuffler.h, playlist.h)
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE src)

set_target_properties_plugin(${CMAKE_PROJECT_NAME} PROPERTIES OUTPUT_NAME ${_name})

if(OBS_PLAYLISTER_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
