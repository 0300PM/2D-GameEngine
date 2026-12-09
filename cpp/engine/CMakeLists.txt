add_library(b2d_engine STATIC
  src/core/engine.cpp
  src/core/event_bus.cpp
  src/core/hash.cpp
  src/core/log.cpp
  src/core/random.cpp
  src/core/save_system.cpp
  src/core/serialization.cpp
  src/core/game_save.cpp
  src/debug/debug_tools.cpp
  src/editor/editor_core.cpp
  src/platform/platform.cpp
  src/platform/export.cpp
  src/world/world_generation.cpp
  src/world/world_environment.cpp
  src/world/world_effects.cpp
  src/world/world_simulation.cpp
  src/world/world_softbody.cpp
  src/world/world_time.cpp
  src/devtools/devtools_core.cpp
  src/devtools/devtools_docs.cpp
  src/devtools/devtools_graph.cpp
  src/devtools/devtools_render.cpp
  src/devtools/devtools_project.cpp
  src/devtools/devtools_pipeline.cpp
  src/perf/optimization.cpp
  src/gameplay/gameplay_system.cpp
  src/core/scheduler.cpp
  src/core/game_pipeline.cpp
  src/core/time.cpp
  src/ecs/world.cpp
  src/ecs/components.cpp
  src/physics/physics_world.cpp
  src/physics/physics_system.cpp
  src/render/camera.cpp
  src/render/sprite_renderer.cpp
  src/render/draw_list.cpp
  src/render/particles.cpp
  src/render/particle_system.cpp
  src/render/lighting_system.cpp
  src/net/network_system.cpp
  src/ai/navigation.cpp
  src/ai/behavior_tree.cpp
  src/ai/dialogue.cpp
  src/assets/resource_manager.cpp
  src/script/script_system.cpp
  src/render/lighting.cpp
  src/render/software_renderer.cpp
  src/input/input.cpp
  src/input/input_system.cpp
  src/assets/asset_manager.cpp
  src/assets/asset_pipeline.cpp
  src/audio/audio_manager.cpp
  src/audio/audio_system.cpp
  src/animation/animation.cpp
  src/animation/animation_controller.cpp
  src/animation/advanced_animation.cpp
  src/animation/easing.cpp
  src/animation/tween.cpp
  src/debug/debug_overlay.cpp
  src/project/project_format.cpp
  src/scene/scene_manager.cpp
  src/scene/scene_flow.cpp
  src/scene/game_object.cpp
  src/tilemap/tilemap.cpp
  src/tilemap/tilemap_system.cpp
  src/plugin/plugin.cpp
  src/frontend/node.cpp
  src/frontend/selector.cpp
  src/frontend/style.cpp
  src/frontend/markup_parser.cpp
  src/frontend/markup_registry.cpp
  src/frontend/document.cpp
  src/frontend/layout.cpp
  src/frontend/ui_renderer.cpp
  src/frontend/ui_tree.cpp
  src/frontend/ui_system.cpp
  src/frontend/game_ui.cpp
  src/frontend/game_elements.cpp
  src/frontend/game_ui_runtime.cpp
  src/frontend/game_script.cpp
)

target_include_directories(b2d_engine PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

target_compile_features(b2d_engine PUBLIC cxx_std_20)

if (MSVC)
  target_compile_definitions(b2d_engine PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(b2d_engine PRIVATE /W4 /permissive- /Zc:__cplusplus /EHsc)
  if (B2D_WARNINGS_AS_ERRORS)
    target_compile_options(b2d_engine PRIVATE /WX)
  endif ()
  if (B2D_FAST_MATH)
    target_compile_options(b2d_engine PRIVATE /fp:fast)
  endif ()
else ()
  target_compile_options(b2d_engine PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
  if (B2D_WARNINGS_AS_ERRORS)
    target_compile_options(b2d_engine PRIVATE -Werror)
  endif ()
  if (B2D_FAST_MATH)
    target_compile_options(b2d_engine PRIVATE -ffast-math)
  endif ()
endif ()

add_library(b2d::engine ALIAS b2d_engine)
