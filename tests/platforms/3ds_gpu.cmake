# The SDK test can use the regular cross build without putting a test program into either download.
function(check_3ds_graphics)
  add_executable(test_3ds_gpu ../tests/platforms/3ds_gpu.cpp)
  target_link_libraries(test_3ds_gpu PRIVATE draw SDL2::SDL2main)
  ctr_create_3dsx(test_3ds_gpu NOSMDH)
endfunction()
cmake_language(DEFER CALL check_3ds_graphics)
