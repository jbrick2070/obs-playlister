# obs-playlister: update check lifecycle wiring and task-queue rules (R-ID-4, R-BEH-1)
# Copyright (C) 2026 Jeffrey A. Brick
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Checks that plugin-main.c opens the updater, wires OBS_FRONTEND_EVENT_FINISHED_LOADING and OBS_FRONTEND_EVENT_EXIT,
# and closes the updater before locale teardown and at unload; and that updater.c uses libobs's task queue without
# locale lookups, sleeps, provider threads or provider-kinds.h. Run with -DSOURCE_DIR=<repo>.

file(READ "${SOURCE_DIR}/src/plugin-main.c" _main)
string(REPLACE "\r" "" _main "${_main}")

foreach(
  _needed
  IN
  ITEMS
    "OBS_FRONTEND_EVENT_FINISHED_LOADING"
    "pl_updater_moment();"
    "OBS_FRONTEND_EVENT_EXIT"
    "obs_module_config_path(PL_UPDATE_STORE_FILE)"
)
  string(FIND "${_main}" "${_needed}" _at)
  if(_at LESS 0)
    message(FATAL_ERROR "update wiring: src/plugin-main.c has no ${_needed}")
  endif()
endforeach()

string(FIND "${_main}" "void obs_module_free_locale(void)\n{" _free_locale)
if(_free_locale LESS 0)
  message(FATAL_ERROR "update wiring: obs_module_free_locale not found in src/plugin-main.c")
endif()
string(SUBSTRING "${_main}" ${_free_locale} -1 _free_locale_body)
string(FIND "${_free_locale_body}" "\n}\n" _free_locale_end)
if(_free_locale_end LESS 0)
  string(FIND "${_free_locale_body}" "\n}" _free_locale_end)
endif()
string(SUBSTRING "${_free_locale_body}" 0 ${_free_locale_end} _free_locale_body)
string(FIND "${_free_locale_body}" "pl_updater_close();" _close_in_free)
string(FIND "${_free_locale_body}" "pl_text_set_lookup(NULL);" _lookup_null)
if(_close_in_free LESS 0)
  message(FATAL_ERROR "update wiring: obs_module_free_locale has no pl_updater_close();")
endif()
if(_lookup_null LESS 0 OR NOT _close_in_free LESS _lookup_null)
  message(
    FATAL_ERROR
    "update wiring: pl_updater_close(); must come before pl_text_set_lookup(NULL); in obs_module_free_locale"
  )
endif()

string(FIND "${_main}" "void obs_module_unload(void)\n{" _unload)
if(_unload LESS 0)
  message(FATAL_ERROR "update wiring: obs_module_unload not found in src/plugin-main.c")
endif()
string(SUBSTRING "${_main}" ${_unload} -1 _unload_body)
string(FIND "${_unload_body}" "\n}\n" _unload_end)
if(_unload_end LESS 0)
  string(FIND "${_unload_body}" "\n}" _unload_end)
endif()
string(SUBSTRING "${_unload_body}" 0 ${_unload_end} _unload_body)
string(FIND "${_unload_body}" "pl_updater_close();" _close_in_unload)
if(_close_in_unload LESS 0)
  message(FATAL_ERROR "update wiring: obs_module_unload has no pl_updater_close();")
endif()

file(READ "${SOURCE_DIR}/src/obs/updater.c" _updater)
string(REPLACE "\r" "" _updater "${_updater}")

foreach(_needed IN ITEMS "os_task_queue_create(" "os_task_queue_destroy(")
  string(FIND "${_updater}" "${_needed}" _at)
  if(_at LESS 0)
    message(FATAL_ERROR "update wiring: src/obs/updater.c has no ${_needed}")
  endif()
endforeach()

foreach(
  _forbidden
  IN
  ITEMS "pl_text(" "obs_module_text(" "os_sleep" "Sleep(" "pl_thread_start(" "provider-kinds.h"
)
  string(FIND "${_updater}" "${_forbidden}" _at)
  if(_at GREATER_EQUAL 0)
    message(FATAL_ERROR "update wiring: src/obs/updater.c must not use ${_forbidden}")
  endif()
endforeach()

string(FIND "${_main}" "pl_updater_open(" _open_at)
string(FIND "${_main}" "pl_update_menu_load();" _menu_at)
if(_open_at LESS 0 OR _menu_at LESS 0 OR NOT _open_at LESS _menu_at)
  message(FATAL_ERROR "update wiring: pl_update_menu_load(); must come after pl_updater_open( in src/plugin-main.c")
endif()

file(READ "${SOURCE_DIR}/src/ui/update-menu.cpp" _menu)
string(REPLACE "\r" "" _menu "${_menu}")
foreach(_needed IN ITEMS "obs_frontend_add_tools_menu_qaction(" "setCheckable(true)")
  string(FIND "${_menu}" "${_needed}" _at)
  if(_at LESS 0)
    message(FATAL_ERROR "update wiring: src/ui/update-menu.cpp has no ${_needed}")
  endif()
endforeach()

file(READ "${SOURCE_DIR}/src/ui/playlist-dock.cpp" _dock)
string(REPLACE "\r" "" _dock "${_dock}")
foreach(_needed IN ITEMS "pl_updater_moment();" "pl_help_open(PL_UPDATE_PAGE_URL")
  string(FIND "${_dock}" "${_needed}" _at)
  if(_at LESS 0)
    message(FATAL_ERROR "update wiring: src/ui/playlist-dock.cpp has no ${_needed}")
  endif()
endforeach()

message(STATUS "update wiring: lifecycle hooks, UI wiring and task-queue rules verified")
