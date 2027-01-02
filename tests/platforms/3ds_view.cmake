# Link the staged Linux game with the 3DS software renderer and panel, replacing only the physical displays.
# own_program.cpp normally sees sys/stat.h through its Linux subprocess support, which __3DS__ turns off.
set_source_files_properties(system/own_program.cpp PROPERTIES COMPILE_OPTIONS "-include;sys/stat.h")
function(attach_screens)
  set_source_files_properties(system/companion.cpp PROPERTIES HEADER_FILE_ONLY TRUE)
  target_sources(system PRIVATE ../platforms/3ds/companion.cpp ../platforms/3ds/panel.cpp ../tests/platforms/3ds_screen.cpp)
  target_sources(app PRIVATE ../platforms/3ds/map.cpp)
endfunction()
cmake_language(DEFER CALL attach_screens)
