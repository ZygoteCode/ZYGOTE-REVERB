# zygote_reverb_ui_snapshot: renders the editor off-screen to a PNG (UI review without a host).
if (ZYGOTE_BUILD_PLUGIN)
    add_executable(zygote_reverb_ui_snapshot UISnapshot/Main.cpp)
    target_link_libraries(zygote_reverb_ui_snapshot PRIVATE zygote_reverb_plugin_shared)
    set_target_properties(zygote_reverb_ui_snapshot PROPERTIES FOLDER "ZYGOTE")
endif()
