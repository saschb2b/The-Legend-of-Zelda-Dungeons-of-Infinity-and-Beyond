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
  draw/submit.cpp draw/sprites.cpp draw/shapes.cpp draw/graphics.cpp draw/sdl_flat.cpp draw/tiles.cpp view/camera.cpp view/sheet.cpp
  view/miniature.cpp view/miniature_light.cpp view/miniature_ground.cpp
  ../platforms/3ds/accelerator.cpp ../platforms/3ds/screens.cpp ../platforms/3ds/panel.cpp APPEND PROPERTY COMPILE_OPTIONS -O3)
target_link_libraries(beyond PRIVATE SDL2::SDL2main)
target_sources(system PRIVATE ../platforms/3ds/screens.cpp ../platforms/3ds/panel.cpp)
target_sources(app PRIVATE ../platforms/3ds/map.cpp)
target_sources(beyond PRIVATE ../platforms/3ds/audio.cpp)
target_link_options(beyond PRIVATE -Wl,--wrap=SDL_SYS_CreateThread -Wl,--wrap=threadCreate)

# The project's .ico already has the launcher-size PNG. Keep the same sign at every size.
set(ctr_icon "${CMAKE_CURRENT_BINARY_DIR}/beyond-48.png")
add_custom_command(OUTPUT "${ctr_icon}"
  COMMAND python3 "${CMAKE_CURRENT_LIST_DIR}/icon.py" "${ctr_icon}"
  DEPENDS ../platforms/3ds/icon.py ../platforms/windows/beyond.ico VERBATIM)
ctr_generate_smdh(OUTPUT beyond.smdh NAME "Dungeons of Infinity and Beyond"
  DESCRIPTION "New Nintendo 3DS - ${BEYOND_VERSION}" AUTHOR "Dungeons of Infinity" ICON "${ctr_icon}")
ctr_create_3dsx(beyond SMDH beyond.smdh)
