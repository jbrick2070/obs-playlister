# obs-playlister: the Help button of the source's Properties (help everywhere, design v2 A6)
# Copyright (C) 2026 Jeffrey A. Brick
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The source's Properties end with the version line, then Help (a plain button: OBS's URL button asks "Open this
# link?" first, which is not one click), then the hidden HelpNoBrowser row. Help opens the browser natively on every
# system: ShellExecuteW (success above 32) on Windows; on macOS and Linux posix_spawnp with the environment a loadable
# module may use, and a waitpid that reaps the child. Run with -DSOURCE_FILE=<playlister-source.c>
# -DOPEN_FILE=<help-open.c>.

file(READ "${SOURCE_FILE}" _source)
string(FIND "${_source}" "static obs_properties_t *mps_properties(void *data)\n{" _start)
if(_start LESS 0)
  message(FATAL_ERROR "help row: mps_properties not found in ${SOURCE_FILE}")
endif()
string(SUBSTRING "${_source}" ${_start} -1 _body)
string(FIND "${_body}" "\n}\n" _end)
string(SUBSTRING "${_body}" 0 ${_end} _body)

string(FIND "${_body}" "S_PLUGIN_VERSION, version.array" _version)
string(FIND "${_body}" "obs_properties_add_button2(props, S_HELP, T_HELP, help_clicked, mps)" _help)
string(FIND "${_body}" "obs_properties_add_text(props, S_HELP_NO_BROWSER" _row)
string(FIND "${_body}" "return props;" _return REVERSE)
if(_version LESS 0 OR _help LESS 0 OR _row LESS 0)
  message(FATAL_ERROR "help row: the version line, the Help button or the HelpNoBrowser row is missing")
endif()
if(NOT (_version LESS _help AND _help LESS _row AND _row LESS _return))
  message(FATAL_ERROR "help row: the order must be the version line, Help, HelpNoBrowser, then nothing else")
endif()
string(SUBSTRING "${_body}" ${_row} -1 _tail)
string(REGEX MATCHALL "obs_properties_add_[a-z_0-9]+[(]" _after "${_tail}")
list(LENGTH _after _after_count)
if(NOT _after_count EQUAL 1)
  message(FATAL_ERROR "help row: a property is added after the HelpNoBrowser row")
endif()
if(_source MATCHES "OBS_BUTTON_URL")
  message(FATAL_ERROR "help row: OBS_BUTTON_URL asks \"Open this link?\" first; Help must open in one click")
endif()

file(READ "${OPEN_FILE}" _open)
foreach(
  _needed
  IN
  ITEMS
    "ShellExecuteW("
    "(INT_PTR)result > 32"
    "MultiByteToWideChar(CP_UTF8"
    "_NSGetEnviron()"
    "posix_spawnp("
    "waitpid("
    "PTHREAD_CREATE_DETACHED"
    "\"xdg-open\""
    "\"open\""
)
  string(FIND "${_open}" "${_needed}" _at)
  if(_at LESS 0)
    message(FATAL_ERROR "help row: help-open.c has no ${_needed}")
  endif()
endforeach()
foreach(
  _forbidden
  IN
  ITEMS "signal(" "sigaction(" "SIGCHLD" "system(" "popen("
)
  string(FIND "${_open}" "${_forbidden}" _at)
  if(_at GREATER_EQUAL 0)
    message(FATAL_ERROR "help row: help-open.c must not use ${_forbidden}")
  endif()
endforeach()
message(STATUS "help row: version, Help, HelpNoBrowser, last; native opener on Windows, macOS and Linux")
