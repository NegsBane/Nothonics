if(NT_PLATFORM STREQUAL "Web")
    nt_add_module(Platform DEPENDS Core Math)
else()
    nt_add_module(Platform DEPENDS Core Math PRIVATE_LIBS NothonicsVulkanHeaders)
endif()

if(NT_PLATFORM STREQUAL "Windows")
    # System libraries only (all part of Windows). XInput and DbgHelp are loaded at run time.
    target_link_libraries(NothonicsPlatform PRIVATE
        user32 gdi32 advapi32 shell32 shcore ole32 imm32 synchronization avrt bcrypt hid ws2_32 iphlpapi winhttp)
endif()
