# Fails if any file under RENDERING_DIR includes an ECS header. The frame packet
# (Rendering/Frame/FramePacket.h) is the only bridge from the game world to the renderer.
#   cmake -DRENDERING_DIR=<Source/Runtime/Rendering> -P CheckNoEcsInRenderer.cmake
file(GLOB_RECURSE _files "${RENDERING_DIR}/*.h" "${RENDERING_DIR}/*.hpp" "${RENDERING_DIR}/*.cpp")
set(_bad "")
foreach(_file IN LISTS _files)
  file(STRINGS "${_file}" _hits REGEX "#[ \t]*include[ \t]*[<\"](entt/|flecs)")
  if(_hits)
    list(APPEND _bad "${_file}: ${_hits}")
  endif()
endforeach()
if(_bad)
  list(JOIN _bad "\n" _report)
  message(FATAL_ERROR "The renderer must read the frame packet, not the ECS:\n${_report}")
endif()
