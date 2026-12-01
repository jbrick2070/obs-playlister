# obs-playlister: the Help texts say Help in OBS's own words (R-UX-24)
# Copyright (C) 2026 Jeffrey A. Brick
# SPDX-License-Identifier: GPL-2.0-or-later
#
# OBS 33's Help menu (Basic.MainMenu.Help in frontend/data/locale/<lang>.ini, Qt mnemonic removed), the same words as
# midi-fadester's tests/fixtures/obs-labels.json. Help is that word exactly; Help.Tooltip, HelpNoBrowser and
# HelpIfNoBrowser must be there and hold it (Russian bends it in the tooltip: "справку"). The two no-browser lines hold
# it in any case, anywhere in the sentence: ASCII letters are compared without case (CMake's TOLOWER folds only those),
# and a word that starts with another letter lists its lower-case form after a "/" (Russian). Lines are read as OBS
# reads them: key="text", spaces allowed around "=". Run with -DLOCALE_DIR=<data/locale>.

set(
  _words
  "en-US|Help|Help|help"
  "de-DE|Hilfe|Hilfe|Hilfe"
  "es-ES|Ayuda|Ayuda|ayuda"
  "fr-FR|Aide|Aide|aide"
  "it-IT|Aiuto|Aiuto|Aiuto"
  "ja-JP|ヘルプ|ヘルプ|ヘルプ"
  "ko-KR|도움말|도움말|도움말"
  "nl-NL|Hulp|Hulp|Hulp"
  "pt-BR|Ajuda|Ajuda|ajuda"
  "ru-RU|Справка|справку|Справка/справка"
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
  if(NOT EXISTS "${LOCALE_DIR}/${_lang}.ini")
    list(APPEND _failures "${_lang}.ini: missing")
    continue()
  endif()
  file(STRINGS "${LOCALE_DIR}/${_lang}.ini" _lines ENCODING UTF-8)
  unset(_text_Help)
  unset(_text_Help.Tooltip)
  unset(_text_HelpNoBrowser)
  unset(_text_HelpIfNoBrowser)
  foreach(_line IN LISTS _lines)
    string(REPLACE "\r" "" _line "${_line}")
    if(_line MATCHES "^[ \t]*(Help|Help[.]Tooltip|HelpNoBrowser|HelpIfNoBrowser)[ \t]*=[ \t]*\"(.*)\"[ \t]*$")
      set(_text_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif()
  endforeach()
  if(NOT DEFINED _text_Help)
    list(APPEND _failures "${_lang}.ini: no Help")
  elseif(NOT _text_Help STREQUAL _help)
    list(APPEND _failures "${_lang}.ini: Help is \"${_text_Help}\", OBS says \"${_help}\"")
  endif()
  if(NOT DEFINED _text_Help.Tooltip)
    list(APPEND _failures "${_lang}.ini: no Help.Tooltip")
  else()
    string(FIND "${_text_Help.Tooltip}" "${_tip}" _at)
    if(_at LESS 0)
      list(APPEND _failures "${_lang}.ini: Help.Tooltip does not say \"${_tip}\"")
    endif()
  endif()
  string(REPLACE "/" ";" _forms "${_nobrowser}")
  list(GET _forms 0 _nobrowser)
  foreach(_key IN ITEMS HelpNoBrowser HelpIfNoBrowser)
    if(NOT DEFINED _text_${_key})
      list(APPEND _failures "${_lang}.ini: no ${_key}")
    else()
      string(TOLOWER "${_text_${_key}}" _lower)
      set(_found FALSE)
      foreach(_form IN LISTS _forms)
        string(TOLOWER "${_form}" _form)
        string(FIND "${_lower}" "${_form}" _at)
        if(_at GREATER_EQUAL 0)
          set(_found TRUE)
        endif()
      endforeach()
      if(NOT _found)
        list(APPEND _failures "${_lang}.ini: ${_key} does not say \"${_nobrowser}\"")
      endif()
    endif()
  endforeach()
endforeach()
if(_failures)
  list(JOIN _failures "\n" _text)
  message(FATAL_ERROR "Help in OBS's words:\n${_text}")
endif()
message(STATUS "Help in OBS's words: 13 languages")
