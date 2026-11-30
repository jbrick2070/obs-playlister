# obs-playlister: the Help texts say Help in OBS's own words (R-UX-24)
# Copyright (C) 2026 Jeffrey A. Brick
# SPDX-License-Identifier: GPL-2.0-or-later
#
# OBS 33's Help menu (Basic.MainMenu.Help in frontend/data/locale/<lang>.ini, Qt mnemonic removed), the same words as
# midi-fadester's tests/fixtures/obs-labels.json. Help is that word exactly; Help.Tooltip and HelpNoBrowser hold it
# (the case a sentence needs; Russian bends it in the tooltip: "справку"). Run with -DLOCALE_DIR=<data/locale>.

set(
  _words
  "en-US|Help|Help|help"
  "de-DE|Hilfe|Hilfe|Hilfe"
  "es-ES|Ayuda|Ayuda|ayuda"
  "fr-FR|Aide|Aide|aide"
  "it-IT|Aiuto|Aiuto|Aiuto"
  "ja-JP|ヘルプ|ヘルプ|ヘルプ"
  "ko-KR|도움말|도움말|도움말"
  "nl-NL|Hulp|Hulp|hulp"
  "pt-BR|Ajuda|Ajuda|ajuda"
  "ru-RU|Справка|справку|Справка"
  "tr-TR|Yardım|Yardım|Yardım"
  "zh-CN|帮助|帮助|帮助"
  "zh-TW|說明|說明|說明"
)
set(_failures "")
foreach(_entry IN LISTS _words)
  string(REPLACE "|" ";" _f "${_entry}")
  list(GET _f 0 _lang)
  list(GET _f 1 _help)
  list(GET _f 2 _tip)
  list(GET _f 3 _nobrowser)
  file(STRINGS "${LOCALE_DIR}/${_lang}.ini" _lines ENCODING UTF-8)
  set(_have_help FALSE)
  foreach(_line IN LISTS _lines)
    if(_line MATCHES "^Help=\"(.*)\"$")
      set(_have_help TRUE)
      if(NOT CMAKE_MATCH_1 STREQUAL _help)
        list(APPEND _failures "${_lang}.ini: Help is \"${CMAKE_MATCH_1}\", OBS says \"${_help}\"")
      endif()
    elseif(_line MATCHES "^Help\.Tooltip=\"(.*)\"$")
      string(FIND "${CMAKE_MATCH_1}" "${_tip}" _at)
      if(_at LESS 0)
        list(APPEND _failures "${_lang}.ini: Help.Tooltip does not say \"${_tip}\"")
      endif()
    elseif(_line MATCHES "^HelpNoBrowser=\"(.*)\"$")
      string(FIND "${CMAKE_MATCH_1}" "${_nobrowser}" _at)
      if(_at LESS 0)
        list(APPEND _failures "${_lang}.ini: HelpNoBrowser does not say \"${_nobrowser}\"")
      endif()
    endif()
  endforeach()
  if(NOT _have_help)
    list(APPEND _failures "${_lang}.ini: no Help")
  endif()
endforeach()
if(_failures)
  list(JOIN _failures "\n" _text)
  message(FATAL_ERROR "Help in OBS's words:\n${_text}")
endif()
message(STATUS "Help in OBS's words: 13 languages")
