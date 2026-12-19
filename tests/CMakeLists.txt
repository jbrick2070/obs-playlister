# obs-playlister CTest suite. Tests link OBS::libobs (util layer only) and run headless.
# Copyright (C) 2026 Jeffrey A. Brick
# SPDX-License-Identifier: GPL-2.0-or-later

if(OS_MACOS)
  # Test executables live outside OBS.app and need the development frameworks and dylibs (as midi-fadester's tests)
  set(CMAKE_SKIP_RPATH FALSE)
  set(CMAKE_XCODE_ATTRIBUTE_LD_RUNPATH_SEARCH_PATHS "")
  set(CMAKE_BUILD_RPATH "${CMAKE_SOURCE_DIR}/.deps/Frameworks;${CMAKE_SOURCE_DIR}/.deps/lib")
  foreach(_prefix IN LISTS CMAKE_PREFIX_PATH)
    list(APPEND CMAKE_BUILD_RPATH "${_prefix}/lib")
  endforeach()
endif()

# Directories holding libobs and its dependency DLLs, put on the test PATH so nothing is copied and nothing is taken
# from an installed OBS or a developer PATH (REQUIREMENTS R-TST-4).
set(_test_dll_dirs "")
foreach(_config IN ITEMS RELEASE RELWITHDEBINFO DEBUG NOCONFIG)
  get_target_property(_libobs_location OBS::libobs IMPORTED_LOCATION_${_config})
  if(_libobs_location)
    cmake_path(GET _libobs_location PARENT_PATH _libobs_dir)
    list(APPEND _test_dll_dirs "${_libobs_dir}")
    break()
  endif()
endforeach()
# Qt's bin folder, for the panel's test (as midi-fadester's tests): on the PATH before the environment is built, or
# Windows cannot find Qt6Core.dll; and Qt's platform plugins beside it
set(_qt_plugins_dir "")
foreach(_config IN ITEMS RELEASE RELWITHDEBINFO DEBUG NOCONFIG)
  get_target_property(_qtcore_location Qt6::Core IMPORTED_LOCATION_${_config})
  if(_qtcore_location)
    cmake_path(GET _qtcore_location PARENT_PATH _qt_bin_dir)
    list(APPEND _test_dll_dirs "${_qt_bin_dir}")
    cmake_path(GET _qt_bin_dir PARENT_PATH _qt_root_dir)
    if(EXISTS "${_qt_root_dir}/plugins/platforms/qwindows.dll")
      set(_qt_plugins_dir "${_qt_root_dir}/plugins")
    endif()
    break()
  endif()
endforeach()
foreach(_prefix IN LISTS CMAKE_PREFIX_PATH)
  if(EXISTS "${_prefix}/share/obs-deps/VERSION" AND EXISTS "${_prefix}/bin")
    list(APPEND _test_dll_dirs "${_prefix}/bin")
  endif()
  if(NOT _qt_plugins_dir AND EXISTS "${_prefix}/plugins/platforms/qwindows.dll")
    set(_qt_plugins_dir "${_prefix}/plugins")
  endif()
endforeach()
list(REMOVE_DUPLICATES _test_dll_dirs)

set(_test_environment "")
foreach(_dir IN LISTS _test_dll_dirs)
  cmake_path(NATIVE_PATH _dir _native_dir)
  list(APPEND _test_environment "PATH=path_list_prepend:${_native_dir}")
endforeach()

# The panel's test: Qt's platform plugins, and on Linux the offscreen platform, which needs no display
set(_ui_test_environment ${_test_environment})
if(OS_MACOS)
  foreach(_prefix IN LISTS CMAKE_PREFIX_PATH)
    if(EXISTS "${_prefix}/plugins/platforms/libqcocoa.dylib")
      set(_qt_plugins_dir "${_prefix}/plugins")
      break()
    endif()
  endforeach()
endif()
if(_qt_plugins_dir)
  cmake_path(NATIVE_PATH _qt_plugins_dir _native_qt_plugins)
  list(APPEND _ui_test_environment "QT_PLUGIN_PATH=set:${_native_qt_plugins}")
  message(STATUS "obs-playlister tests: Qt6 plugins dir: ${_qt_plugins_dir}")
endif()
if(OS_LINUX)
  list(APPEND _ui_test_environment "QT_QPA_PLATFORM=set:offscreen")
endif()
message(STATUS "obs-playlister tests: DLL search dirs: ${_test_dll_dirs}")

# One executable per suite: links only OBS::libobs and runs with the DLL directories above on its PATH
function(obs_playlister_add_test name)
  add_executable(${name} ${ARGN})
  target_include_directories(${name} PRIVATE "${CMAKE_SOURCE_DIR}/src")
  target_link_libraries(${name} PRIVATE OBS::libobs)
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION "${_test_environment}")
endfunction()

# Upstream shuffler self-tests (shuffler.c TEST_SHUFFLER block) plus regression tests, see test-shuffler.c
obs_playlister_add_test(test-shuffler test-shuffler.c "${CMAKE_SOURCE_DIR}/src/core/random.c")
# upstream's self-tests compare int loop counters with size_t fields; they are kept as upstream wrote them (R-TST-4)
target_compile_options(test-shuffler PRIVATE $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wno-sign-compare>)
# The shuffler's guards as the plugin is built, with asserts compiled out (R-UP-74)
obs_playlister_add_test(test-shuffler-release test-shuffler-release.c "${CMAKE_SOURCE_DIR}/src/core/random.c")
# The shuffle's own random numbers: seeded, the same on every thread, even over any range
obs_playlister_add_test(test-random test-random.c "${CMAKE_SOURCE_DIR}/src/core/random.c")
# The player's command FIFO
obs_playlister_add_test(test-command-queue test-command-queue.c "${CMAKE_SOURCE_DIR}/src/core/command-queue.c")
# Which end of the child may auto-advance
obs_playlister_add_test(test-load-tracker test-load-tracker.c "${CMAKE_SOURCE_DIR}/src/core/load-tracker.c")
# The child's audio on its way from the capture callback to video_tick
obs_playlister_add_test(test-audio-queue test-audio-queue.c "${CMAKE_SOURCE_DIR}/src/core/audio-queue.c")
# What the player does with a change of the child's settings while the child does not play (R-UP-87)
obs_playlister_add_test(test-child-settings test-child-settings.c "${CMAKE_SOURCE_DIR}/src/core/child-settings.c")
# Container entries: copies, natural order, the extension filter, display order, modes and occurrence keys
set(_core "${CMAKE_SOURCE_DIR}/src/core")
obs_playlister_add_test(test-entry test-entry.c "${_core}/entry-list.c")
obs_playlister_add_test(test-natural test-natural.c "${_core}/natural.c")
obs_playlister_add_test(test-filter test-filter.c "${_core}/filter.c")
obs_playlister_add_test(test-sort test-sort.c "${_core}/sort.c" "${_core}/natural.c" "${_core}/entry-list.c")
obs_playlister_add_test(test-modes test-modes.c "${_core}/modes.c" "${_core}/sort.c" "${_core}/natural.c")
obs_playlister_add_test(test-keys test-keys.c "${_core}/keys.c" "${_core}/sort.c" "${_core}/natural.c")
# What a row does with a new snapshot while an item plays: delete, eviction and renames (R-DIR-8)
obs_playlister_add_test(test-merge test-merge.c "${_core}/merge.c" "${_core}/entry-list.c")
# R-KEY-1 key folding at the Win32 boundary and on macOS (R-MAC-4); Linux keys are the text unchanged (R-LNX-5). And
# the system's character sets, for a playlist a server sends in one (R-REM-10), on all three.
if(WIN32)
  obs_playlister_add_test(test-fold-key test-fold-key.c "${CMAKE_SOURCE_DIR}/src/providers/fold-key-win.c")
elseif(OS_MACOS)
  obs_playlister_add_test(test-fold-key test-fold-key.c "${CMAKE_SOURCE_DIR}/src/providers/fold-key-mac.c")
  target_link_libraries(test-fold-key PRIVATE ${_playlister_macos_frameworks})
else()
  obs_playlister_add_test(test-fold-key test-fold-key.c "${CMAKE_SOURCE_DIR}/src/providers/fold-key-linux.c")
endif()
# The folder provider's write-complete gate and watch modes against a fake folder (R-DIR-3, R-DIR-4)
obs_playlister_add_test(test-folder-state test-folder-state.c "${_core}/folder-state.c")
# What a listing does with a subfolder whose error may pass: fail and keep the list, or leave it out (R-DIR-1)
obs_playlister_add_test(test-subfolder-failures test-subfolder-failures.c "${_core}/subfolder-failures.c")
obs_playlister_add_test(test-row-kind test-row-kind.c "${_core}/row-kind.c" "${_core}/filter.c" "${_core}/url.c")
obs_playlister_add_test(
  test-startup
  test-startup.c
  "${_core}/startup.c"
  "${_core}/row-kind.c"
  "${_core}/filter.c"
  "${_core}/url.c"
)
# When an item that took too long to start may be loaded again (R-UP-92)
obs_playlister_add_test(test-retry test-retry.c "${_core}/retry.c")
# The frame hold that keeps the replaced item's last picture until the next item's first frame (R-BEH-8)
obs_playlister_add_test(test-frame-hold test-frame-hold.c "${_core}/frame-hold.c")
# The size a source reports while it is not playing (R-BEH-7)
obs_playlister_add_test(test-source-size test-source-size.c "${_core}/source-size.c")
# What a list change does to a source that is paused, stopped or at the end of its list
obs_playlister_add_test(test-standstill test-standstill.c "${_core}/standstill.c")
# Playlists (R-REM-1): URL and path resolution, M3U and PLS against fixtures
obs_playlister_add_test(test-url test-url.c "${_core}/url.c")
# What the Playlist dock shows: its lines, times and progress (R-DOCK)
obs_playlister_add_test(
  test-dock-model
  test-dock-model.c
  "${_core}/dock-model.c"
  "${_core}/url.c"
  "${_core}/keys.c"
  "${_core}/sort.c"
  "${_core}/natural.c"
)
# The Playlist dock's panel drawn off screen: its parts, colours and signals (R-DOCK-10)
add_executable(
  test-dock-view
  test-dock-view.cpp
  "${CMAKE_SOURCE_DIR}/src/ui/playlist-dock-view.cpp"
  "${CMAKE_SOURCE_DIR}/src/ui/console-frame.cpp"
  "${CMAKE_SOURCE_DIR}/src/obs/update-check.c"
  "${_core}/version.c"
  "${_core}/dock-model.c"
  "${_core}/text.c"
  "${_core}/url.c"
  "${_core}/keys.c"
  "${_core}/sort.c"
  "${_core}/natural.c"
)
set_target_properties(test-dock-view PROPERTIES AUTOMOC ON)
target_include_directories(test-dock-view PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(test-dock-view PRIVATE OBS::libobs Qt6::Core Qt6::Gui Qt6::Widgets)
target_compile_definitions(test-dock-view PRIVATE QT_NO_KEYWORDS "PL_LOCALE_DIR=\"${CMAKE_SOURCE_DIR}/data/locale\"")
target_compile_options(
  test-dock-view
  PRIVATE $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wno-quoted-include-in-framework-header -Wno-comma>
)
add_test(NAME test-dock-view COMMAND test-dock-view)
set_tests_properties(test-dock-view PROPERTIES ENVIRONMENT_MODIFICATION "${_ui_test_environment}")
# User-visible text by locale key, with English when no locale is loaded, and placeholders (R-I18N-1, R-I18N-2)
obs_playlister_add_test(test-text test-text.c "${_core}/text.c")
# The update check's pure parts: versions, GitHub's reply, update-check.json and the 24 h rule (R-ID-4)
obs_playlister_add_test(test-version test-version.c "${_core}/version.c")
obs_playlister_add_test(
  test-update-check
  test-update-check.c
  "${CMAKE_SOURCE_DIR}/src/obs/update-check.c"
  "${_core}/version.c"
  "${_core}/text.c"
)
# The Help button (design v2 A6): the suite's shared language vectors, the page URL, and on macOS and Linux the
# opener's child (a later failure is reported, every child is reaped, an opener outliving unload is no zombie). It
# never opens a browser.
obs_playlister_add_test(
  test-help
  test-help.c
  "${CMAKE_SOURCE_DIR}/src/obs/help-url.c"
  "${CMAKE_SOURCE_DIR}/src/obs/help-open.c"
)
# PL_HELP_TEST_HOOKS: the test-only hooks of help-open.c and help-button.c, never in the plugin
target_compile_definitions(
  test-help
  PRIVATE PL_HELP_TEST_HOOKS "PL_HELP_VECTORS_FILE=\"${CMAKE_CURRENT_SOURCE_DIR}/vectors/help-lang.tsv\""
)
if(WIN32)
  target_link_libraries(test-help PRIVATE shell32)
else()
  target_link_libraries(test-help PRIVATE Threads::Threads)
endif()
# the vector file is the suite's shared copy (its SHA-256), and a changed copy is caught
add_test(
  NAME check-help-vectors
  COMMAND
    "${CMAKE_COMMAND}" "-DVECTORS_FILE=${CMAKE_CURRENT_SOURCE_DIR}/vectors/help-lang.tsv" -P
    "${CMAKE_CURRENT_SOURCE_DIR}/check-help-vectors.cmake"
)
# a changed copy fails with a non-zero exit and the mismatch itself reported (expect-failure.cmake)
add_test(
  NAME check-help-vectors-catches-a-change
  COMMAND
    "${CMAKE_COMMAND}" "-DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/check-help-vectors.cmake"
    "-DSCRIPT_ARGS=-DVECTORS_FILE=${CMAKE_CURRENT_SOURCE_DIR}/vectors/help-lang.tsv|||-DEXPECTED_SHA256=0000000000000000000000000000000000000000000000000000000000000000"
    "-DEXPECT=help-lang.tsv has SHA-256 2cc378cd|||the suite's copies have 0000" -P
    "${CMAKE_CURRENT_SOURCE_DIR}/expect-failure.cmake"
)
# The Help rows on a headless libobs: a failure at once, a later failure through the weak source to a Properties
# rebuild, a source gone by then, Properties without a source (an answer within the wait, none yet), an opener that
# answers before it returns (a stand-in opener: no browser)
obs_playlister_add_test(
  test-help-button
  test-help-button.c
  "${CMAKE_SOURCE_DIR}/src/obs/help-button.c"
  "${CMAKE_SOURCE_DIR}/src/obs/help-url.c"
  "${CMAKE_SOURCE_DIR}/src/obs/help-open.c"
)
target_compile_definitions(test-help-button PRIVATE PL_HELP_TEST_HOOKS)
target_link_libraries(test-help-button PRIVATE plugin-support)
if(WIN32)
  target_link_libraries(test-help-button PRIVATE shell32)
else()
  target_link_libraries(test-help-button PRIVATE Threads::Threads)
endif()
# libobs on Linux needs an X display to start (its hotkeys open one, obs-nix-x11.c): CI runs ctest under xvfb-run, so
# it runs there. With no DISPLAY at all it reports itself skipped (exit 77); with one, a failed start fails the test.
# On Windows and macOS it always runs.
if(NOT WIN32 AND NOT OS_MACOS)
  set_tests_properties(test-help-button PROPERTIES SKIP_RETURN_CODE 77)
endif()
# Help, its tooltip and the two no-browser lines say Help as OBS's Help menu does, in all 13 languages; a wrong word
# and a missing text are reported (fixtures/help-label-bad: Italian "Guida", a Dutch file without Help.Tooltip, a
# Spanish one without HelpIfNoBrowser, and three that pass: German with spaces around "=", Turkish and Russian with
# the word in lower case mid-sentence)
add_test(
  NAME check-help-label
  COMMAND
    "${CMAKE_COMMAND}" "-DLOCALE_DIR=${CMAKE_SOURCE_DIR}/data/locale" -P
    "${CMAKE_CURRENT_SOURCE_DIR}/check-help-label.cmake"
)
# a non-zero exit, the three faults reported in any order, and nothing about the German, Turkish or Russian file
# (expect-failure.cmake)
add_test(
  NAME check-help-label-catches-a-wrong-word
  COMMAND
    "${CMAKE_COMMAND}" "-DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/check-help-label.cmake"
    "-DSCRIPT_ARGS=-DLOCALE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/help-label-bad"
    "-DEXPECT=it-IT.ini: Help is \"Guida\", OBS says \"Aiuto\"|||nl-NL.ini: no Help.Tooltip|||es-ES.ini: no HelpIfNoBrowser"
    "-DFORBID=de-DE.ini|||tr-TR.ini|||ru-RU.ini" -P "${CMAKE_CURRENT_SOURCE_DIR}/expect-failure.cmake"
)
# the Help rows come after the version line, a plain button, a native opener, the watcher thread joined at unload
add_test(
  NAME check-help-row
  COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/check-help-row.cmake"
)
# the update check lifecycle wiring and task-queue rules (R-ID-4, R-BEH-1)
add_test(
  NAME check-update-wiring
  COMMAND
    "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/check-update-wiring.cmake"
)
set(
  _list_parse
  "${_core}/list-parse.c"
  "${_core}/url.c"
  "${_core}/filter.c"
  "${_core}/keys.c"
  "${_core}/sort.c"
  "${_core}/natural.c"
  "${_core}/entry-list.c"
)
obs_playlister_add_test(test-parse-m3u test-parse-m3u.c "${_core}/parse-m3u.c" ${_list_parse})
obs_playlister_add_test(test-parse-pls test-parse-pls.c "${_core}/parse-pls.c" ${_list_parse})
foreach(_test IN ITEMS test-parse-m3u test-parse-pls)
  target_compile_definitions(${_test} PRIVATE "FIXTURE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/fixtures/playlists\"")
endforeach()
set(_providers "${CMAKE_SOURCE_DIR}/src/providers")
# Every provider source: provider.c starts either kind, so both tests build both
set(
  _provider_sources
  "${_providers}/provider.c"
  "${_providers}/provider-folder.c"
  "${_providers}/provider-list.c"
  "${_providers}/publication.c"
  "${_core}/entry-list.c"
  "${_core}/filter.c"
  "${_core}/folder-state.c"
  "${_core}/keys.c"
  "${_core}/merge.c"
  "${_core}/modes.c"
  "${_core}/natural.c"
  "${_core}/sort.c"
  "${_core}/subfolder-failures.c"
  "${_core}/list-parse.c"
  "${_core}/parse-m3u.c"
  "${_core}/parse-pls.c"
  "${_core}/text.c"
  "${_core}/url.c"
)
if(WIN32)
  list(
    APPEND
    _provider_sources
    "${_providers}/folder-os-win.c"
    "${_providers}/fetch-winhttp.c"
    "${_providers}/fold-key-win.c"
    "${_providers}/os-win.c"
  )
elseif(OS_MACOS)
  list(
    APPEND
    _provider_sources
    "${_providers}/folder-os-mac.c"
    "${_providers}/fetch-curl.c"
    "${_providers}/fold-key-mac.c"
    "${_providers}/os-posix.c"
  )
else()
  list(
    APPEND
    _provider_sources
    "${_providers}/folder-os-linux.c"
    "${_providers}/fetch-curl.c"
    "${_providers}/fold-key-linux.c"
    "${_providers}/os-posix.c"
  )
endif()
# The folder provider on real folders and files (R-DIR-1..11, R-LNX-3, R-LNX-4)
obs_playlister_add_test(test-provider-folder test-provider-folder.c ${_provider_sources})
# The list provider through a stand-in fetcher and on real playlist files (R-REM-1, R-REM-4, R-LIST-1, D-12, R-LNX-10)
obs_playlister_add_test(test-provider-list test-provider-list.c ${_provider_sources})
# One HTTP GET against a server inside the test on 127.0.0.1, through the platform's fetcher (R-REM-5, R-LNX-6)
if(WIN32)
  obs_playlister_add_test(
    test-fetch
    test-fetch.c
    "${_providers}/fetch-winhttp.c"
    "${_providers}/os-win.c"
    "${_core}/url.c"
  )
  target_link_libraries(test-fetch PRIVATE winhttp ws2_32)
else()
  obs_playlister_add_test(
    test-fetch
    test-fetch.c
    "${_providers}/fetch-curl.c"
    "${_providers}/os-posix.c"
    "${_core}/url.c"
  )
  target_link_libraries(test-fetch PRIVATE CURL::libcurl Threads::Threads)
endif()
# the providers log through obs_log
foreach(_test IN ITEMS test-provider-folder test-provider-list test-fetch)
  target_link_libraries(${_test} PRIVATE plugin-support)
endforeach()
# The update check against a stand-in fetcher on libobs's task queue: on, off, the 24 h rule, the hour after no answer,
# the answer kept, a stop within 1 s (R-ID-4). No request leaves the test.
if(WIN32)
  obs_playlister_add_test(
    test-updater
    test-updater.c
    "${CMAKE_SOURCE_DIR}/src/obs/updater.c"
    "${CMAKE_SOURCE_DIR}/src/obs/update-check.c"
    "${_core}/version.c"
    "${_core}/text.c"
    "${_core}/url.c"
    "${_providers}/fetch-winhttp.c"
    "${_providers}/os-win.c"
  )
  target_link_libraries(test-updater PRIVATE plugin-support winhttp)
else()
  obs_playlister_add_test(
    test-updater
    test-updater.c
    "${CMAKE_SOURCE_DIR}/src/obs/updater.c"
    "${CMAKE_SOURCE_DIR}/src/obs/update-check.c"
    "${_core}/version.c"
    "${_core}/text.c"
    "${_core}/url.c"
    "${_providers}/fetch-curl.c"
    "${_providers}/os-posix.c"
  )
  target_link_libraries(test-updater PRIVATE plugin-support CURL::libcurl Threads::Threads)
endif()
target_compile_definitions(test-updater PRIVATE PL_UPDATER_TEST_HOOKS)
foreach(_test IN ITEMS test-provider-folder test-provider-list)
  if(WIN32)
    target_link_libraries(${_test} PRIVATE winhttp)
  else()
    target_link_libraries(${_test} PRIVATE CURL::libcurl Threads::Threads ${_playlister_macos_frameworks})
  endif()
endforeach()

# The verdict of the OBS harness (tests/obs/run-harness.sh) against made-up logs: a run fails when OBS had to be ended
# on exit, when a leak is reported, when a check fails and when fewer checks ran than expected. Needs only a bash.
if(UNIX)
  find_program(_bash bash)
  if(_bash)
    add_test(NAME test-harness-verdict COMMAND "${_bash}" "${CMAKE_CURRENT_SOURCE_DIR}/obs/test-harness-verdict.sh")
  endif()
endif()

# Every locale key used in src/ is in en-US.ini (R-TST-1); the second test proves the check fails on a missing key
add_test(
  NAME check-locale-keys
  COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/check-locale-keys.cmake"
)
add_test(
  NAME check-locale-keys-fails-on-missing-key
  COMMAND
    "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
    "-DEXTRA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/locale-missing-key.c" -P
    "${CMAKE_CURRENT_SOURCE_DIR}/check-locale-keys.cmake"
)
set_tests_properties(
  check-locale-keys-fails-on-missing-key
  PROPERTIES PASS_REGULAR_EXPRESSION "LocaleKeyThatIsNotInTheLocaleFile \\(.*locale-missing-key\\.c\\)"
)
# the same in C++, with the call wrapped after pl_text( as clang-format may wrap it
add_test(
  NAME check-locale-keys-fails-on-missing-key-in-cpp
  COMMAND
    "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
    "-DEXTRA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/locale-missing-key-ui.cpp" -P
    "${CMAKE_CURRENT_SOURCE_DIR}/check-locale-keys.cmake"
)
set_tests_properties(
  check-locale-keys-fails-on-missing-key-in-cpp
  PROPERTIES PASS_REGULAR_EXPRESSION "LocaleKeyThatIsNotInTheLocaleFileUi \\(.*locale-missing-key-ui\\.cpp\\)"
)

# Every translation matches en-US.ini: the same keys and placeholders, UTF-8 without BOM (R-I18N-4). A clean set with
# awkward characters must pass, and each kind of fault must be caught (check-locale-files-bad.cmake)
add_test(
  NAME check-locale-files
  COMMAND
    "${CMAKE_COMMAND}" "-DLOCALE_DIR=${CMAKE_SOURCE_DIR}/data/locale"
    # the twelve languages beside English (R-I18N-3 plus Italian, 1.5.0): a missing file fails
    "-DREQUIRED_LOCALES=zh-CN,es-ES,pt-BR,ru-RU,ja-JP,de-DE,fr-FR,it-IT,ko-KR,zh-TW,tr-TR,nl-NL" -P
    "${CMAKE_CURRENT_SOURCE_DIR}/check-locale-files.cmake"
)
add_test(
  NAME check-locale-files-passes-a-good-file
  COMMAND
    "${CMAKE_COMMAND}" "-DLOCALE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/locale-good" -P
    "${CMAKE_CURRENT_SOURCE_DIR}/check-locale-files.cmake"
)
foreach(
  _case
  IN
  ITEMS
    "missing-key|de-DE\.ini: missing key Gone"
    "extra-key|de-DE\.ini: extra key Extra"
    "repeated-key|de-DE\.ini: key Extra appears more than once"
    "placeholder|de-DE\.ini: Greeting has placeholders"
    "stray-quote|de-DE\.ini: Plain has a quote that is not escaped"
    "bom|fr-FR\.ini: starts with a BOM"
    "invalid-utf8|fr-FR\.ini: not valid UTF-8"
    "file-name|german\.ini: not named like de-DE\.ini"
)
  string(REPLACE "|" ";" _parts "${_case}")
  list(GET _parts 0 _name)
  list(GET _parts 1 _expected)
  add_test(
    NAME check-locale-files-catches-${_name}
    COMMAND
      "${CMAKE_COMMAND}" "-DFIXTURE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/locale-bad"
      "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/locale-bad-${_name}" -P
      "${CMAKE_CURRENT_SOURCE_DIR}/check-locale-files-bad.cmake"
  )
  set_tests_properties(check-locale-files-catches-${_name} PROPERTIES PASS_REGULAR_EXPRESSION "${_expected}")
endforeach()

# OBS's Plugin Manager metadata the build made (manifest.json), with this platform's os_arch (none is made on a Linux
# CPU other than x86_64 and aarch64: cmake/linux/helpers.cmake); and the check catches an unfilled variable and missing
# keys
if(OS_WINDOWS)
  set(_manifest_os_arch "^windows-x64$")
elseif(OS_MACOS)
  set(_manifest_os_arch "^macos-(universal|arm64|x86_64)$")
else()
  set(_manifest_os_arch "^linux-(x86_64|aarch64)$")
endif()
get_property(_no_manifest GLOBAL PROPERTY PLUGIN_NO_MANIFEST)
if(NOT _no_manifest)
  add_test(
    NAME check-manifest
    COMMAND
      "${CMAKE_COMMAND}" "-DMANIFEST=${CMAKE_BINARY_DIR}/manifest.json" "-DEXPECT_VERSION=${PLUGIN_VERSION}"
      "-DEXPECT_OS_ARCH_REGEX=${_manifest_os_arch}" -P "${CMAKE_CURRENT_SOURCE_DIR}/check-manifest.cmake"
  )
endif()
add_test(
  NAME check-manifest-catches-unfilled
  COMMAND
    "${CMAKE_COMMAND}" "-DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/check-manifest.cmake"
    "-DSCRIPT_ARGS=-DMANIFEST=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/manifest-unfilled.json|||-DEXPECT_VERSION=0.0.1|||-DEXPECT_OS_ARCH_REGEX=."
    "-DEXPECT=@PLUGIN_VERSION@ was not filled in" -P "${CMAKE_CURRENT_SOURCE_DIR}/expect-failure.cmake"
)
add_test(
  NAME check-manifest-catches-missing-keys
  COMMAND
    "${CMAKE_COMMAND}" "-DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/check-manifest.cmake"
    "-DSCRIPT_ARGS=-DMANIFEST=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/manifest-incomplete.json|||-DEXPECT_VERSION=0.0.2|||-DEXPECT_OS_ARCH_REGEX=^macos-"
    "-DEXPECT=urls.support is missing|||has_icon is not true or false|||version is 0.0.1, expected 0.0.2|||os_arch is windows-x64"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/expect-failure.cmake"
)
