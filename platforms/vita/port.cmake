# Options for the SDK in package.py. We use SDL's GXM renderer and its built-in shaders.
if(NOT BEYOND_SDL_FLAT OR NOT BEYOND_OFFLINE OR BEYOND_SDL_SURFACE OR NOT BEYOND_PACK)
  message(FATAL_ERROR "Build the Vita with platforms/build.py vita")
endif()

# The SDK enables both GXM and VitaGL in SDL2. The latter brings in a separate shader compiler.
# Leave those optional function pointers empty in SDL's video driver table, including the native
# message box that swaps VitaGL buffers. The game draws its own first page and missing-file prompt.
get_target_property(libraries SDL2::SDL2-static INTERFACE_LINK_LIBRARIES)
list(FILTER libraries EXCLUDE REGEX ":(vitaGL|vitashark|mathneon|SceShaccCg_stub)>$")
set_property(TARGET SDL2::SDL2-static PROPERTY INTERFACE_LINK_LIBRARIES "${libraries}")
foreach(callback IN ITEMS LoadLibrary UnloadLibrary GetProcAddress CreateContext DeleteContext
                          MakeCurrent SetSwapInterval GetSwapInterval SwapWindow)
  target_link_options(beyond PRIVATE "-Wl,--defsym,VITA_GLES_${callback}=0")
endforeach()
target_link_options(beyond PRIVATE -Wl,--defsym,VITA_ShowMessageBox=0
                                   -Wl,--gc-sections,-u,sceUserMainThreadStackSize,-u,_newlib_heap_size_user)
