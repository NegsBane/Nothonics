nt_add_module(Customization DEPENDS Core Math)
if(NT_BUILD_TESTS)
    target_link_libraries(CustomizationTests PRIVATE Nothonics::Platform) # to write the shared test cases
endif()
