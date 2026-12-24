# The game's scripts as C++ code (docs/COMPILER.md): makes the library `scripts`, and the programs of tests/native_*.cpp.

add_library(direct STATIC compiler/direct.cpp)
target_link_libraries(direct PUBLIC library)

# Usually those that lie beside the engine. Without any (-DBEYOND_SCRIPTS=) the program interprets the ones in the game file, as the
# recordings of docs/TESTS.md need it.
get_filename_component(game ${CMAKE_CURRENT_SOURCE_DIR}/../game ABSOLUTE)
if(NOT EXISTS ${game}/names.json)
  set(game "")
endif()
set(BEYOND_SCRIPTS "${game}" CACHE PATH "A folder with the scripts of the game, which become part of the program. If it is empty, those in the game file are interpreted")
set(BEYOND_COMPILE_OPTIONS "" CACHE STRING "More options for compiler/compile.py, with ; in between")
set(BEYOND_SCRIPT_OPTIONS "" CACHE STRING "More options of the C++ compiler for the scripts only, with ; in between")

if(BEYOND_SCRIPTS)
  if(EXISTS ${BEYOND_SCRIPTS}/tables.cpp)  # somebody has run the compiler already
    set(made ${BEYOND_SCRIPTS})
  else()
    set(made ${CMAKE_CURRENT_BINARY_DIR}/scripts)
  endif()
  set(sources ${made}/tables.cpp)
  foreach(n RANGE 23)  # FILES in output.py
    if(n LESS 10)
      set(n 0${n})
    endif()
    list(APPEND sources ${made}/scripts_${n}.cpp)
  endforeach()

  add_library(scripts STATIC ${sources})
  target_compile_options(scripts PRIVATE -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror ${BEYOND_SCRIPT_OPTIONS})
  target_link_libraries(scripts PUBLIC direct)

  if(NOT made STREQUAL BEYOND_SCRIPTS)
    find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
    set(options --scripts ${BEYOND_SCRIPTS} --names ${BEYOND_SCRIPTS}/names.json --out ${made} ${BEYOND_COMPILE_OPTIONS})
    file(GLOB_RECURSE inputs CONFIGURE_DEPENDS ${BEYOND_SCRIPTS}/*.gml)
    # The headers, because no name in the C++ code may be one of theirs.
    file(GLOB compiler CONFIGURE_DEPENDS compiler/*.py compiler/*.txt compiler/*.h core/*.h data/*.h draw/*.h library/*.h script/*.h world/*.h)
    list(APPEND inputs ${BEYOND_SCRIPTS}/names.json ${compiler} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gml.py ${CMAKE_CURRENT_SOURCE_DIR}/tools/additions.py)
    if(EXISTS ${BEYOND_SCRIPTS}/additions.txt)
      list(APPEND options --additions ${BEYOND_SCRIPTS}/additions.txt)
      list(APPEND inputs ${BEYOND_SCRIPTS}/additions.txt)
    endif()
    # It leaves files alone that stay the same, so the time of a file of its own says when it ran.
    add_custom_command(OUTPUT ${made}/made.txt BYPRODUCTS ${sources}
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/compiler/compile.py ${options}
      COMMAND ${CMAKE_COMMAND} -E touch ${made}/made.txt
      DEPENDS ${inputs} COMMENT "Turning the game's scripts into C++" VERBATIM)
    add_custom_target(make_scripts DEPENDS ${made}/made.txt)
    add_dependencies(scripts make_scripts)
  endif()
endif()

add_custom_target(test_native)
if(BEYOND_SCRIPTS)
  add_executable(test_native_nonsense tests/script_nonsense.cpp)
  target_compile_definitions(test_native_nonsense PRIVATE BEYOND_SCRIPTS BEYOND_LIBRARY_LIST="${CMAKE_CURRENT_SOURCE_DIR}/compiler/library.txt")
  target_link_libraries(test_native_nonsense PRIVATE scripts ${test_needs})
  add_dependencies(test_native test_native_nonsense)
endif()
file(GLOB tests CONFIGURE_DEPENDS tests/native_*.cpp)
foreach(test ${tests})
  get_filename_component(program ${test} NAME_WE)
  add_executable(test_${program} ${test})
  target_link_libraries(test_${program} PRIVATE direct ${test_needs})
  add_dependencies(test_native test_${program})
endforeach()
