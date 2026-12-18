# SimpleRenderer - a small software 3D renderer built on BlueJay.
add_executable(simple_renderer main.cpp SpinningShapes.cpp)

# The engine owns the window and input. EnTT is the game's own ECS (the engine
# uses flecs internally and never exposes either), so the example links it itself.
target_link_libraries(simple_renderer PRIVATE BlueJay::Engine EnTT::EnTT)

if (TARGET BlueJay::Tracy::TracyClient)
	target_link_libraries(simple_renderer PRIVATE BlueJay::Client EnTT::EnTT)
else()
	target_link_libraries(simple_renderer PRIVATE BlueJay::Engine EnTT::EnTT)
endif()

if(MSVC)
  target_compile_options(simple_renderer PRIVATE /W4 /permissive-)
else()
  target_compile_options(simple_renderer PRIVATE -Wall -Wextra)
endif()
