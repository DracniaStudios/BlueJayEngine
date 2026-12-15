# Example projects for BlueJay. Enabled from the root build with
#   -DBLUEJAY_BUILD_EXAMPLES=ON
add_subdirectory(SimpleRenderer)

enable_testing()
add_test(NAME flythrough COMMAND simple_renderer --flythrough --seconds 10)
set_tests_properties(flythrough PROPERTIES LABELS benchmark)
# Step 2: the simulation must not depend on the window. The headless run needs no
# display, so CI can run it; the comparison opens a window and needs a GPU.
add_test(NAME headless_runs COMMAND simple_renderer --headless --ticks 120)
add_test(NAME headless_matches_windowed
  COMMAND "${CMAKE_COMMAND}" -DEXE=$<TARGET_FILE:simple_renderer> -DTICKS=120
          -P "${CMAKE_CURRENT_SOURCE_DIR}/CompareSimulationHash.cmake")
set_tests_properties(headless_matches_windowed PROPERTIES LABELS gpu)
