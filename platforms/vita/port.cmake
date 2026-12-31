# Options for the SDK in package.py. SDL also offers a GL driver with an optional shader compiler.
# Only GXM is used, so leave that compiler optional even on systems without it.
if(NOT BEYOND_SDL_FLAT OR NOT BEYOND_OFFLINE OR BEYOND_SDL_SURFACE OR NOT BEYOND_PACK)
  message(FATAL_ERROR "Build the Vita with platforms/build.py vita")
endif()
get_target_property(libraries SDL2::SDL2-static INTERFACE_LINK_LIBRARIES)
string(REPLACE "SceShaccCg_stub>" "SceShaccCg_stub_weak>" libraries "${libraries}")
set_property(TARGET SDL2::SDL2-static PROPERTY INTERFACE_LINK_LIBRARIES "${libraries}")
target_link_options(beyond PRIVATE -Wl,--gc-sections,-u,sceUserMainThreadStackSize,-u,_newlib_heap_size_user)
