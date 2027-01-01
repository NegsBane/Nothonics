nt_add_pack(Models ASSETS Assets GPU_TESTS PACKS Basics DEPENDS Core Math Asset Geometry Navigation Physics Render Runtime Characters Customization)
nt_add_material_shader(NothonicsModelsPack SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/Shaders/HairStrands.slang)
nt_add_material_shader(NothonicsModelsPack SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/Shaders/PersonSkin.slang)
nt_add_material_shader(NothonicsModelsPack SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/Shaders/PersonEye.slang)
