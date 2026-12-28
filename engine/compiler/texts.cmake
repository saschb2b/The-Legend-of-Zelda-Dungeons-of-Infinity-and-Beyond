# The words of the game (docs/TEXT.md): texts.cpp with the English ones, which the library `language` gets, language/keys.h, with which C++ code names them,
# and texts.json for the compiler of the scripts.

# Usually the scripts and the words that lie beside the engine. Without any scripts (-DBEYOND_SCRIPTS=) the program interprets the ones in the game file, as
# the recordings of docs/TESTS.md need it. The words are always there, because the program itself has some, too.
get_filename_component(game ${CMAKE_CURRENT_SOURCE_DIR}/../game ABSOLUTE)
set(words ${game}/text/en)
if(NOT EXISTS ${game}/names.json)
  set(game "")
endif()
set(BEYOND_SCRIPTS "${game}" CACHE PATH "A folder with the scripts of the game, which become part of the program. If it is empty, those in the game file are interpreted")
if(BEYOND_SCRIPTS AND EXISTS ${BEYOND_SCRIPTS}/tables.cpp)  # somebody has run the compiler already
  set(made ${BEYOND_SCRIPTS})
else()
  set(made ${CMAKE_CURRENT_BINARY_DIR}/scripts)
endif()
if(BEYOND_SCRIPTS AND EXISTS ${BEYOND_SCRIPTS}/text/en)
  set(words ${BEYOND_SCRIPTS}/text/en)
endif()

folder(language core)
target_sources(language PRIVATE ${made}/texts.cpp)
target_include_directories(language PUBLIC ${made})
if(NOT made STREQUAL BEYOND_SCRIPTS)
  find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
  file(GLOB inputs CONFIGURE_DEPENDS ${words}/*.po)
  # It leaves files alone that stay the same, so the time of a file of its own says when it ran.
  add_custom_command(OUTPUT ${made}/words.txt BYPRODUCTS ${made}/texts.cpp ${made}/language/keys.h ${made}/texts.json
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/compiler/texts.py ${words} ${made}
    COMMAND ${CMAKE_COMMAND} -E touch ${made}/words.txt
    DEPENDS ${inputs} ${CMAKE_CURRENT_SOURCE_DIR}/compiler/texts.py ${CMAKE_CURRENT_SOURCE_DIR}/compiler/cpp.py ${CMAKE_CURRENT_SOURCE_DIR}/tools/po.py
    COMMENT "Reading the words of the game" VERBATIM)
  add_custom_target(make_texts DEPENDS ${made}/words.txt)
  add_dependencies(language make_texts)
endif()
