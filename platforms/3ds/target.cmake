if(NOT TARGET scripts OR NOT BEYOND_OFFLINE OR NOT BEYOND_SDL_SURFACE OR NOT BEYOND_SDL_FLAT)
  message(FATAL_ERROR "The New 3DS needs the game scripts, offline mode and the flat SDL surface")
endif()
enable_language(ASM)
ctr_add_shader_library(room_shader "${CMAKE_CURRENT_LIST_DIR}/room.v.pica")
dkp_add_embedded_binary_library(room_program room_shader)
target_link_libraries(draw PRIVATE room_program citro3d)
target_sources(draw PRIVATE ../platforms/3ds/accelerator.cpp)
set_source_files_properties(app/screen_sdl.cpp draw/sdl_flat.cpp view/miniature.cpp PROPERTIES COMPILE_DEFINITIONS BEYOND_CTR_GRAPHICS)
# The large generated script library stays at -Os. Allow inlining in the loops that touch every tile or pixel.
set_property(SOURCE world/picture.cpp world/events.cpp world/layers.cpp world/world.cpp
  script/native.cpp script/native_code.cpp script/rules.cpp script/variables.cpp
  draw/submit.cpp draw/sprites.cpp draw/shapes.cpp draw/graphics.cpp draw/sdl_flat.cpp draw/sdl_parchment.cpp draw/tiles.cpp view/camera.cpp view/sheet.cpp
  view/miniature.cpp view/miniature_light.cpp view/miniature_ground.cpp view/miniature_daylight.cpp
  view/outlines.cpp view/own_tones.cpp view/room_picture.cpp view/tile_pictures.cpp
  view/ground_painter.cpp view/ground_looks.cpp view/ground_edges.cpp view/ground_fields.cpp view/ground_age.cpp view/ground_slabs.cpp view/ground_reader.cpp
  view/room_builder.cpp view/room_cells.cpp view/relief_builder.cpp view/prop_builder.cpp view/meadow_builder.cpp
  view/plants.cpp view/leaves.cpp view/crowns.cpp view/forest_crowns.cpp view/lobed.cpp view/clipped.cpp view/hedges.cpp
  view/wood.cpp view/wood_maker.cpp view/wood_stock.cpp view/modeller.cpp view/storey_builder.cpp view/upper_storey.cpp view/storey_colours.cpp
  ../platforms/3ds/accelerator.cpp ../platforms/3ds/screens.cpp ../platforms/3ds/panel.cpp APPEND PROPERTY COMPILE_OPTIONS -O3)
target_link_libraries(beyond PRIVATE SDL2::SDL2main)
set_source_files_properties(system/companion.cpp PROPERTIES HEADER_FILE_ONLY TRUE)
target_sources(system PRIVATE ../platforms/3ds/companion.cpp ../platforms/3ds/screens.cpp ../platforms/3ds/panel.cpp)
target_sources(app PRIVATE ../platforms/3ds/map.cpp)
target_sources(beyond PRIVATE ../platforms/3ds/audio.cpp)
target_link_options(beyond PRIVATE -Wl,--wrap=SDL_SYS_CreateThread -Wl,--wrap=threadCreate)

# Bake the first picture with the game's own backdrop and Clear font on the build host.
# The 3DS can then show both LCDs before opening the pack.
set(welcome_sources ../platforms/3ds/welcome_art.cpp system/first_light.cpp
  core/png.cpp core/zip.cpp core/crc32.cpp core/unzip.cpp core/unzip_stream.cpp)
set(welcome_data "${CMAKE_CURRENT_BINARY_DIR}/welcome.bin")
add_custom_command(OUTPUT "${welcome_data}"
  COMMAND c++ -std=c++17 -O2 -I. ${welcome_sources} -o "${CMAKE_CURRENT_BINARY_DIR}/welcome-art"
  COMMAND "${CMAKE_COMMAND}" -E chdir ../game "${CMAKE_CURRENT_BINARY_DIR}/welcome-art" "${welcome_data}"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  DEPENDS ${welcome_sources} ../platforms/3ds/welcome.h ../platforms/3ds/panel.h system/first_window.h
    ../game/setup/scene.png ../game/setup/title.png ../game/pictures/letters.txt ../game/pictures/sNovaSans.png VERBATIM)
add_custom_target(welcome_data_file DEPENDS "${welcome_data}")
dkp_set_target_file(welcome_data_file "${welcome_data}")
dkp_add_embedded_binary_library(welcome_art welcome_data_file)
target_sources(system PRIVATE ../platforms/3ds/welcome.cpp)
target_link_libraries(system PRIVATE welcome_art)
target_sources(beyond PRIVATE ../platforms/3ds/prepare.cpp ../platforms/3ds/download.cpp)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PORT_CURL REQUIRED IMPORTED_TARGET libcurl)
target_link_libraries(beyond PRIVATE PkgConfig::PORT_CURL)

# The project's .ico already has the launcher-size PNG. Keep the same sign at every size.
set(ctr_icon "${CMAKE_CURRENT_BINARY_DIR}/beyond-48.png")
add_custom_command(OUTPUT "${ctr_icon}"
  COMMAND python3 "${CMAKE_CURRENT_LIST_DIR}/icon.py" "${ctr_icon}"
  DEPENDS ../platforms/3ds/icon.py ../platforms/windows/beyond.ico VERBATIM)
ctr_generate_smdh(OUTPUT beyond.smdh NAME "Dungeons of Infinity and Beyond"
  DESCRIPTION "New Nintendo 3DS - ${BEYOND_VERSION}" AUTHOR "Dungeons of Infinity" ICON "${ctr_icon}")
ctr_create_3dsx(beyond SMDH beyond.smdh)
