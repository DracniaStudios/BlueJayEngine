# Example projects for BlueJay. Enabled from the root build with
#   -DBLUEJAY_BUILD_EXAMPLES=ON
add_subdirectory(SimpleRenderer)

enable_testing()
add_test(NAME flythrough COMMAND simple_renderer --flythrough --seconds 10)
set_tests_properties(flythrough PROPERTIES LABELS benchmark)