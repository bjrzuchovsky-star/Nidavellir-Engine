add_executable(ts_admin
  main.cpp
  GfxHost.cpp
  SmokeGfx.cpp
  ShowcaseShot.cpp
  SmokeRuntime.cpp
  SmokeCollision.cpp
  SmokeAnimation.cpp
  SmokeAnimEditor.cpp
  SmokeScripting.cpp
  SmokeScriptRuntime.cpp
  SmokeScriptEditor.cpp
  SmokeScriptsMulti.cpp
  SmokeNetwork.cpp
  SmokePlugins.cpp
  SmokeSurvival.cpp
  SmokeShipyard.cpp
  SmokeAudio.cpp
  Smoke3D.cpp
  SmokePresent.cpp
  SmokeRealm.cpp
  SmokeWindow.cpp
  SmokeSwitch.cpp
  Smoke3DEditor.cpp
  SmokeAnim3D.cpp
  SmokeAI.cpp
  SmokeAIWorld.cpp
  SmokeAIMenu.cpp
  SmokeProfiler.cpp
  SmokeMmo.cpp
  SmokeStory.cpp
  SmokeVR.cpp
  SmokeTools.cpp
  SmokeTransform.cpp
  SmokeCamera.cpp
  SmokeAttach.cpp
  SmokePrefab.cpp
  SmokeAssets.cpp
  SmokeMeta.cpp
  SmokeModels.cpp
  SmokeMeshParts.cpp
  SmokeGmod.cpp
  GmodCli.cpp
  SmokeBounds.cpp
  SmokeBigModel.cpp
  SmokeUi.cpp
  SmokeFx.cpp
  ExportCli.cpp
  SmokeGraph.cpp
  SmokeNative.cpp
  SmokeTemplates.cpp
  SmokeTemplatesPlay.cpp
  SmokeTradingPost.cpp
  SmokeCSharp.cpp
  SmokePhysics.cpp
  BenchPhysics.cpp
  SmokePhysics2D.cpp
  SmokePhysicsEditor.cpp
  SmokeLocTiles.cpp
  SmokeTerrain.cpp
  SmokeVault.cpp
  SmokeUx.cpp
  SmokeUpdate.cpp
  SmokeTeam.cpp
  SmokeClan.cpp
  SmokeLogin.cpp
  SmokeMouseLook.cpp
  SmokePluginSplit.cpp
  VaultCli.cpp
  TerrainShot.cpp
)
ts_win_resources(ts_admin "Nidavellir Engine editor and Project Manager")
nidavellir_attach_steam(ts_admin)


target_link_libraries(ts_admin
  PRIVATE
    ts_core
    ts_platform
    ts_render
    ts_input
    ts_net
    ts_mp
    ts_physics
    ts_scene
    ts_runtime
    ts_gfx
    ts_editor
    ts_store
    ts_plugin
    ts_plugins_builtin
    ts_ai
    ts_ai3d
    ts_weather3d
    ts_story3d
    ts_lua
    ts_render3d
    ts_world3d
    ts_physics3d
    ts_plugins_3d
    ts_xr
    ts_imgui
    ts_imgui_vk
    ts_audio
    ts_audio3d
    ts_ui
    ts_vault_lib
    ts_team
    ts_fx
    ts_export
    ts_vfs
)

if(WIN32)
  target_link_libraries(ts_admin PRIVATE ts_imgui_dx12)
endif()
# dxcompiler.dll / dxil.dll from the same arch folder as the dxc that baked
# the shaders, so a runtime HLSL compile loads the host compiler.
if(COMMAND nidavellir_copy_dxc_runtime)
  nidavellir_copy_dxc_runtime(ts_admin)
endif()

target_compile_features(ts_admin PRIVATE cxx_std_20)

# --smoke loads the sample dynamic plugin from the build tree.
target_compile_definitions(ts_admin PRIVATE
  TS_SAMPLE_PLUGIN_DIR="${CMAKE_BINARY_DIR}/plugins"
  TS_ENGINE_VERSION="${PROJECT_VERSION}"
  TS_REPO_DIR="${PROJECT_SOURCE_DIR}")
add_dependencies(ts_admin ts_plugin_lantern)

# Ship the engine templates next to ts_admin (<exe dir>/templates); runs
# every build so edited templates are picked up.
add_custom_target(ts_admin_templates ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          "${PROJECT_SOURCE_DIR}/templates" "$<TARGET_FILE_DIR:ts_admin>/templates"
  COMMENT "Copying engine templates next to ts_admin")
add_dependencies(ts_admin_templates ts_admin)

# MSVC: enable UTF-8 source and avoid min/max macros interfering with ImGui.
if(MSVC)
  target_compile_options(ts_admin PRIVATE /utf-8)
  target_compile_definitions(ts_admin PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
