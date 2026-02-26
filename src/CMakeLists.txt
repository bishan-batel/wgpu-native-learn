file(GLOB_RECURSE na-test_sources CONFIGURE_DEPENDS "./*.cc")

add_executable(na-test ${na-test_sources})

target_include_directories(na-test PUBLIC ./)

target_link_libraries(na-test PRIVATE crab::crab fmt webgpu glfw glfw3webgpu cpptrace::cpptrace spdlog::spdlog_header_only)
target_copy_webgpu_binaries(na-test)

target_compile_options(na-test PUBLIC 
		-Wall 
		-Werror 
		-Wpedantic 
		-Wextra 
)

if(WIN32)
  add_custom_command(
    TARGET na-test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:cpptrace::cpptrace>
    $<TARGET_FILE_DIR:na-test>
  )
endif()
add_custom_command(
  TARGET na-test POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
  ${CMAKE_CURRENT_SOURCE_DIR}/../shaders
  $<TARGET_FILE_DIR:na-test>/shaders
)
