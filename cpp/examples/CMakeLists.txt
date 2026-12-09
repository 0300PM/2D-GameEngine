add_executable(b2d_breakout breakout/main.cpp breakout/breakout.cpp)
target_link_libraries(b2d_breakout PRIVATE b2d_engine)

add_executable(b2d_ui_preview breakout/ui_preview.cpp)
target_link_libraries(b2d_ui_preview PRIVATE b2d_engine)

add_executable(b2d_custom_tags_demo custom_tags_demo.cpp)
target_link_libraries(b2d_custom_tags_demo PRIVATE b2d_engine)

add_executable(b2d_sprite_demo sprite_demo.cpp)
target_link_libraries(b2d_sprite_demo PRIVATE b2d_engine)

add_custom_target(copy_example_ui ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/breakout/ui
          ${CMAKE_CURRENT_BINARY_DIR}/ui
  COMMENT "Copying example ui assets")
add_dependencies(b2d_breakout copy_example_ui)
add_dependencies(b2d_ui_preview copy_example_ui)

add_executable(b2d_game_object_demo game_object_demo.cpp)
target_link_libraries(b2d_game_object_demo PRIVATE b2d_engine)

add_executable(b2d_physics_demo physics_demo.cpp)
target_link_libraries(b2d_physics_demo PRIVATE b2d_engine)

add_executable(b2d_tilemap_animation_demo tilemap_animation_demo.cpp)
target_link_libraries(b2d_tilemap_animation_demo PRIVATE b2d_engine)

add_executable(b2d_final_stage_demo final_stage_demo.cpp)
target_link_libraries(b2d_final_stage_demo PRIVATE b2d_engine)

add_executable(b2d_lighting_ai_demo lighting_ai_demo.cpp)
target_link_libraries(b2d_lighting_ai_demo PRIVATE b2d_engine)

add_executable(b2d_assets_script_demo assets_script_demo.cpp)
target_link_libraries(b2d_assets_script_demo PRIVATE b2d_engine)

add_executable(b2d_game_pipeline_demo game_pipeline_demo.cpp)
target_link_libraries(b2d_game_pipeline_demo PRIVATE b2d_engine)

add_executable(b2d_editor_gameplay_demo editor_gameplay_demo.cpp)
target_link_libraries(b2d_editor_gameplay_demo PRIVATE b2d_engine)

add_executable(b2d_optimization_network_demo optimization_network_demo.cpp)
target_link_libraries(b2d_optimization_network_demo PRIVATE b2d_engine)
