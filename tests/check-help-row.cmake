# obs-playlister: the Help rows of the source's Properties (R-UX-24, help everywhere design v2 A6)
# Copyright (C) 2026 Jeffrey A. Brick
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The source's Properties end with the version line, then the Help rows (help-button.c: a plain Help button, since
# OBS's URL button asks "Open this link?" first, then the hidden HelpNoBrowser row). Help opens the browser natively:
# ShellExecuteW (success above 32) on Windows; on macOS and Linux posix_spawn of /bin/sh with the environment a loadable
# module may use, the opener in a background subshell (so it is never this process's child and never its zombie), the
# sh's signals at their defaults and unblocked without touching OBS's, the opener without the status pipe (3>&-), pipe
# ends close-on-exec and the read end non-blocking, a PATH search that passes over directories, and one watcher thread
# that reaps each sh and is joined at module unload. test-help-button checks the rows'
# behaviour; this checks how the plugin wires them. Run with -DSOURCE_DIR=<repo>.

file(READ "${SOURCE_DIR}/src/obs/playlister-source.c" _source)
string(REPLACE "\r" "" _source "${_source}") # a CRLF checkout reads the same
string(FIND "${_source}" "static obs_properties_t *mps_properties(void *data)\n{" _start)
if(_start LESS 0)
  message(FATAL_ERROR "help row: mps_properties not found")
endif()
string(SUBSTRING "${_source}" ${_start} -1 _body)
string(FIND "${_body}" "\n}\n" _end)
string(SUBSTRING "${_body}" 0 ${_end} _body)
string(FIND "${_body}" "S_PLUGIN_VERSION, version.array" _version)
string(FIND "${_body}" "S_UPDATE_LINE, line.array" _update)
string(FIND "${_body}" "pl_help_button_add(props, mps ? &mps->help : NULL);" _help)
string(FIND "${_body}" "return props;" _return REVERSE)
if(_version LESS 0 OR _help LESS 0)
  message(FATAL_ERROR "help row: the version line or the Help rows are missing from mps_properties")
endif()
if(_update LESS 0 OR NOT _update LESS _version)
  message(FATAL_ERROR "help row: the update line must come before the version line")
endif()
if(NOT (_version LESS _help AND _help LESS _return))
  message(FATAL_ERROR "help row: the Help rows must come after the version line")
endif()
string(SUBSTRING "${_body}" ${_help} -1 _tail)
string(REGEX MATCHALL "obs_properties_add_[a-z_0-9]+[(]" _after "${_tail}")
list(LENGTH _after _after_count)
if(NOT _after_count EQUAL 0)
  message(FATAL_ERROR "help row: a property is added after the Help rows")
endif()

file(READ "${SOURCE_DIR}/src/obs/help-button.c" _button)
string(REPLACE "\r" "" _button "${_button}")
string(FIND "${_button}" "obs_properties_add_button2(props, PL_HELP_PROPERTY" _b)
string(FIND "${_button}" "obs_properties_add_text(props, PL_HELP_NO_BROWSER_PROPERTY" _r)
if(_b LESS 0 OR _r LESS 0 OR NOT _b LESS _r)
  message(FATAL_ERROR "help row: help-button.c must add the Help button, then the HelpNoBrowser row")
endif()
foreach(_file IN ITEMS _source _button)
  if(${_file} MATCHES "OBS_BUTTON_URL")
    message(FATAL_ERROR "help row: OBS_BUTTON_URL asks \"Open this link?\" first; Help must open in one click")
  endif()
endforeach()

file(READ "${SOURCE_DIR}/src/obs/help-open.c" _open)
string(REPLACE "\r" "" _open "${_open}")
foreach(
  _needed
  IN
  ITEMS
    "ShellExecuteW("
    "(INT_PTR)result > 32"
    "MultiByteToWideChar(CP_UTF8"
    "_NSGetEnviron()"
    "posix_spawn(&pid, \"/bin/sh\""
    "POSIX_SPAWN_SETSIGDEF"
    "POSIX_SPAWN_SETSIGMASK"
    "3>&-"
    "O_CLOEXEC"
    "FD_CLOEXEC"
    "O_NONBLOCK"
    "S_ISREG("
    "waitpid("
    "pthread_join("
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
  ITEMS "signal(" "sigaction(" "fork(" "system(" "popen(" "PTHREAD_CREATE_DETACHED"
)
  string(FIND "${_open}" "${_forbidden}" _at)
  if(_at GREATER_EQUAL 0)
    message(FATAL_ERROR "help row: help-open.c must not use ${_forbidden}")
  endif()
endforeach()

file(READ "${SOURCE_DIR}/src/plugin-main.c" _main)
string(REPLACE "\r" "" _main "${_main}")
string(FIND "${_main}" "void obs_module_unload(void)\n{" _unload)
if(_unload LESS 0)
  message(FATAL_ERROR "help row: obs_module_unload not found")
endif()
string(SUBSTRING "${_main}" ${_unload} -1 _unload_body)
string(FIND "${_unload_body}" "\n}\n" _unload_end)
string(SUBSTRING "${_unload_body}" 0 ${_unload_end} _unload_body)
string(FIND "${_unload_body}" "pl_help_open_shutdown();" _shutdown)
if(_shutdown LESS 0)
  message(FATAL_ERROR "help row: obs_module_unload must join the Help watcher thread (pl_help_open_shutdown)")
endif()
message(
  STATUS
  "help row: update line, version, Help, HelpNoBrowser, last; native opener; watcher thread joined at unload"
)
