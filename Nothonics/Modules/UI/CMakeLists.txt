nt_add_module(UI GPU_TESTS DEPENDS Core Math Platform Asset RHI)

nt_add_shaders(NothonicsUI SOURCE ${NT_ENGINE_DIR}/Shaders/UI.slang ENTRIES uiVertex:vertex uiFragment:fragment)
if(TARGET UITests)
    target_link_libraries(UITests PRIVATE Nothonics::Render) # to save pictures
endif()
