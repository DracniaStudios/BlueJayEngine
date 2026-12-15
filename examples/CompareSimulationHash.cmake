# Runs simple_renderer headless and windowed for the same number of fixed ticks and
# fails unless both print the same SimulationHash.
#   cmake -DEXE=<path to simple_renderer> -DTICKS=600 -P CompareSimulationHash.cmake
foreach(_mode IN ITEMS headless windowed)
  if(_mode STREQUAL "headless")
    set(_args --headless --ticks ${TICKS})
  else()
    set(_args --ticks ${TICKS})
  endif()
  execute_process(COMMAND "${EXE}" ${_args}
    OUTPUT_VARIABLE _out ERROR_VARIABLE _err RESULT_VARIABLE _result)
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR "${_mode} run failed (${_result}):\n${_out}\n${_err}")
  endif()
  string(REGEX MATCH "SimulationHash: ([0-9a-f]+)" _match "${_out}")
  if(NOT _match)
    message(FATAL_ERROR "${_mode} run printed no SimulationHash:\n${_out}")
  endif()
  set(_hash_${_mode} "${CMAKE_MATCH_1}")
endforeach()

if(NOT _hash_headless STREQUAL _hash_windowed)
  message(FATAL_ERROR "Headless ${_hash_headless} != windowed ${_hash_windowed}")
endif()
message(STATUS "Both runs: ${_hash_headless}")
