# What engine/ does not have yet for iPhone and iPad, put into the program from outside: CMAKE_PROJECT_beyond_INCLUDE names this file. It goes when
# engine/system has its own.
enable_language(OBJCXX)
set(CMAKE_OBJCXX_STANDARD 17)
set(STAND_IN ${CMAKE_CURRENT_LIST_DIR})
function(add_stand_in)
  add_library(stand_in STATIC ${STAND_IN}/download.mm ${STAND_IN}/main.mm)
  target_compile_options(stand_in PRIVATE -fobjc-arc -Wall -Wextra)
  target_include_directories(stand_in PRIVATE ${CMAKE_SOURCE_DIR})
  target_link_libraries(stand_in PUBLIC sdl "-framework Foundation" "-framework UIKit")
  target_link_libraries(system INTERFACE stand_in)
endfunction()
cmake_language(DEFER CALL add_stand_in)
