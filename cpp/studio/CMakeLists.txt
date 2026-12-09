add_library(b2d_studio STATIC
  src/studio_bridge.cpp
  src/studio_schema.cpp
  src/studio_modules.cpp
  src/studio_commands.cpp
  src/studio_payloads.cpp
  src/studio_api.cpp
)

target_include_directories(b2d_studio PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_SOURCE_DIR}/engine/include
)

target_compile_features(b2d_studio PUBLIC cxx_std_20)
target_link_libraries(b2d_studio PUBLIC b2d::engine)

if (MSVC)
  target_compile_definitions(b2d_studio PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(b2d_studio PRIVATE /W4 /permissive- /Zc:__cplusplus /EHsc)
  if (B2D_WARNINGS_AS_ERRORS)
    target_compile_options(b2d_studio PRIVATE /WX)
  endif ()
else ()
  target_compile_options(b2d_studio PRIVATE -Wall -Wextra -Wpedantic)
  if (B2D_WARNINGS_AS_ERRORS)
    target_compile_options(b2d_studio PRIVATE -Werror)
  endif ()
endif ()

add_library(b2d::studio ALIAS b2d_studio)
