# Games: a program with its assets, icon and version, and what players download.
#
# nt_add_game(<name>
#     SOURCES <file>...
#     [HOST <file>...]         those with main(), which calls runtime::startGame. Then the code in SOURCES can change while
#                              the game runs: see Runtime/GameModule.h
#     [SERVER <file>...]       those with the main() of a dedicated server, which calls runtime::runHeadless: for the program
#                              <name>Server, with the same SOURCES and NT_GAME_SERVER=1. Not for the Web
#     [EDITOR]                 the program <name>Editor: the scene editor, which knows the components of the game and plays it.
#                              One of the SOURCES needs NT_GAME(YourGame). Not for the Web and Shipping
#     [TITLE <text>] [VERSION <1.2.3>] [COMPANY <text>] [COPYRIGHT <text>]
#     [ICON <picture.png>]     the engine's if missing
#     [REFLECT <header>...]    types marked with NT_REFLECT in them are described in <name of the header>.reflect.h
#     [ASSETS <folder>]        cooked into <name>.ntpak next to the program
#     [MODULES <module>...]    besides Runtime
#     [PACKS <pack>...])       asset packs: see Packs/CMakeLists.txt
#   Targets: <name>, <name>Code with HOST, and <name>_package for players: on Windows <name>Setup.exe, on the Web a folder for the server.
#   For the Web, <name>_serve shows the game in a browser on this computer.
#   With EDITOR also <name>Editor: Docs/Editor.md.
#   With SERVER also <name>Server, and <name>Server_package: a folder to copy to the computer that serves.
#
# nt_windows_resources(<target> ICON ... TITLE ... VERSION ... COMPANY ... COPYRIGHT ...)
#   Icon and version of an existing program. Projects must enable the language RC on Windows.
#
# Cooking needs NtCook, a Windows program. Web builds compile it once for themselves.

set(_NT_GAME_DIR ${CMAKE_CURRENT_LIST_DIR} CACHE INTERNAL "")

# _nt_find_tool(Cook|Reflect|Serve): sets NT_TOOL_COMMAND and NT_TOOL_DEPENDS.
function(_nt_find_tool TOOL)
    if(NOT NT_PLATFORM STREQUAL "Web")
        set(NT_TOOL_COMMAND $<TARGET_FILE:Nt${TOOL}> PARENT_SCOPE)
        set(NT_TOOL_DEPENDS Nt${TOOL} PARENT_SCOPE)
        return()
    endif()
    set(tools ${CMAKE_BINARY_DIR}/HostTools)
    set(tool ${tools}/Nothonics/Tools/${TOOL}/Nt${TOOL}.exe)
    if(NOT TARGET NtHostTools)
        cmake_path(GET NT_ENGINE_DIR PARENT_PATH root)
        add_custom_command(OUTPUT ${tools}/build.ninja
            COMMAND ${CMAKE_COMMAND} -S ${root} -B ${tools} -G Ninja -DCMAKE_TOOLCHAIN_FILE=${NT_ENGINE_DIR}/CMake/Toolchains/Windows-x64-llvm-mingw.cmake
                -DCMAKE_BUILD_TYPE=Development -DNT_BUILD_TESTS=OFF
            COMMENT "Preparing the asset tools for this computer" VERBATIM USES_TERMINAL)
        # In every build, because the engine may have changed; if not, this takes a moment and changes nothing.
        add_custom_target(NtHostTools
            COMMAND ${CMAKE_COMMAND} --build ${tools} --target NtCook NtReflect NtServe
            DEPENDS ${tools}/build.ninja BYPRODUCTS ${tools}/Nothonics/Tools/Cook/NtCook.exe ${tools}/Nothonics/Tools/Reflect/NtReflect.exe
                ${tools}/Nothonics/Tools/Serve/NtServe.exe
            COMMENT "Building the asset tools for this computer" VERBATIM USES_TERMINAL)
    endif()
    set(NT_TOOL_COMMAND ${tool} PARENT_SCOPE)
    set(NT_TOOL_DEPENDS NtHostTools ${tool} PARENT_SCOPE)
endfunction()

# nt_reflect(<target> <header>...): describes the types in them that are marked with NT_REFLECT (see Core/Reflection.h), for
# #include "<name of the header>.reflect.h".
function(nt_reflect TARGET)
    _nt_find_tool(Reflect)
    set(folder ${CMAKE_CURRENT_BINARY_DIR}/Reflected)
    foreach(header IN LISTS ARGN)
        get_filename_component(header ${header} ABSOLUTE)
        get_filename_component(name ${header} NAME_WLE)
        add_custom_command(OUTPUT ${folder}/${name}.reflect.h
            COMMAND ${CMAKE_COMMAND} -E make_directory ${folder}
            COMMAND ${NT_TOOL_COMMAND} ${header} ${folder}/${name}.reflect.h
            DEPENDS ${header} ${NT_TOOL_DEPENDS}
            COMMENT "Describing the types in ${name}.h" VERBATIM)
        target_sources(${TARGET} PRIVATE ${folder}/${name}.reflect.h)
    endforeach()
    target_include_directories(${TARGET} PRIVATE ${folder})
endfunction()

# nt_cook_assets(<target> <folder> [<name>]): <name>.ntpak (<target>.ntpak) next to the program, whenever a file in the folder changes. For the Web
# it is in parts of NT_WEB_PART_SIZE megabytes, in the folder <target>.parts (see Asset/Package.h).
set(NT_WEB_PART_SIZE 4 CACHE STRING "Megabytes of each part of the asset packages for the Web; 0: one file")
# Pictures in them are not larger than NT_WEB_TEXTURE_SIZE pixels: browsers keep them uncompressed in memory.
set(NT_WEB_TEXTURE_SIZE 0 CACHE STRING "Pixels that textures for the Web have at most; 0: as large as they are")
function(nt_cook_assets TARGET FOLDER)
    set(name ${TARGET})
    if(ARGC GREATER 2)
        set(name ${ARGV2})
    endif()
    get_filename_component(folder ${FOLDER} ABSOLUTE)
    file(GLOB_RECURSE files CONFIGURE_DEPENDS ${folder}/*)
    _nt_find_tool(Cook)
    if(NT_PLATFORM STREQUAL "Web")
        set(kind --target=web --parts=${NT_WEB_PART_SIZE})
        if(NT_WEB_TEXTURE_SIZE GREATER 0)
            list(APPEND kind --max-texture=${NT_WEB_TEXTURE_SIZE})
        endif()
    else()
        set(kind --target=windows)
    endif()
    set(package ${CMAKE_CURRENT_BINARY_DIR}/${name}.ntpak)
    add_custom_command(OUTPUT ${package}
        COMMAND ${NT_TOOL_COMMAND} ${folder} ${package} ${kind} --cache=${CMAKE_CURRENT_BINARY_DIR}/Cooked
        DEPENDS ${files} ${NT_TOOL_DEPENDS}
        COMMENT "Cooking the assets of ${name}" VERBATIM)
    set(cooked ${TARGET}_assets)
    if(NOT name STREQUAL TARGET)
        set(cooked ${TARGET}_${name}_assets)
    endif()
    add_custom_target(${cooked} ALL DEPENDS ${package})
    add_dependencies(${TARGET} ${cooked})
    set_property(TARGET ${TARGET} APPEND PROPERTY NT_PACKAGE_FILES ${package})
    if(NT_PLATFORM STREQUAL "Web" AND NT_WEB_PART_SIZE GREATER 0)
        set_property(TARGET ${TARGET} APPEND PROPERTY NT_PACKAGE_PARTS ${CMAKE_CURRENT_BINARY_DIR}/${name}.parts)
    endif()
endfunction()

# nt_cook_pack_assets(<target> <pack>...): the same for the files of asset packs, for those that have some: "ModelsPack" gives Models.ntpak.
# nt_add_game does it for its PACKS.
function(nt_cook_pack_assets TARGET)
    foreach(pack IN LISTS ARGN)
        get_target_property(folder Nothonics${pack} NT_PACK_ASSETS)
        if(folder)
            string(REGEX REPLACE "Pack$" "" pack ${pack})
            nt_cook_assets(${TARGET} ${folder} ${pack})
        endif()
    endforeach()
endfunction()

# nt_windows_manifest(<target>): sharp on every display, paths of any length, and arguments in UTF-8.
function(nt_windows_manifest TARGET)
    if(NT_PLATFORM STREQUAL "Windows")
        file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.manifest.rc CONTENT "1 24 \"@_NT_GAME_DIR@/Windows/App.manifest\"\n" @ONLY)
        target_sources(${TARGET} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.manifest.rc)
        if(MSVC)
            target_link_options(${TARGET} PRIVATE /MANIFEST:NO)
        endif()
    endif()
endfunction()

function(nt_windows_resources TARGET)
    cmake_parse_arguments(ARG "" "ICON;TITLE;VERSION;COMPANY;COPYRIGHT" "" ${ARGN})
    if(NOT NT_PLATFORM STREQUAL "Windows")
        return()
    endif()
    nt_windows_manifest(${TARGET})
    if(NOT ARG_ICON)
        set(ARG_ICON ${NT_ENGINE_DIR}/Resources/Icon.png)
    endif()
    if(NOT ARG_TITLE)
        set(ARG_TITLE ${TARGET})
    endif()
    if(NOT ARG_VERSION)
        set(ARG_VERSION 1.0.0)
    endif()
    get_filename_component(picture ${ARG_ICON} ABSOLUTE)
    set(NT_RC_ICON ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.ico)
    add_custom_command(OUTPUT ${NT_RC_ICON} COMMAND NtCook --icon ${picture} ${NT_RC_ICON} DEPENDS ${picture} NtCook COMMENT "Making the icon of ${TARGET}" VERBATIM)
    set(NT_RC_NAME ${TARGET})
    set(NT_RC_TITLE "${ARG_TITLE}")
    set(NT_RC_VERSION ${ARG_VERSION})
    set(NT_RC_COMPANY "${ARG_COMPANY}")
    set(NT_RC_COPYRIGHT "${ARG_COPYRIGHT}")
    string(REGEX MATCHALL "[0-9]+" numbers "${ARG_VERSION}.0.0.0.0")
    list(SUBLIST numbers 0 4 numbers)
    list(JOIN numbers "," NT_RC_NUMBERS)
    configure_file(${_NT_GAME_DIR}/Windows/Resources.rc.in ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.rc @ONLY)
    target_sources(${TARGET} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.rc)
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.rc PROPERTIES OBJECT_DEPENDS ${NT_RC_ICON} COMPILE_OPTIONS "$<IF:$<BOOL:${MSVC}>,/c65001,-c65001>")
    set_target_properties(${TARGET} PROPERTIES NT_ICON ${NT_RC_ICON})
endfunction()

# nt_package_game(<target> TITLE ... VERSION ... COMPANY ...): the target <target>_package, and for the Web <target>_serve.
# THIRD_PARTY_NOTICES.txt goes along: the licenses of the engine and of what is in it ask for that.
function(nt_package_game TARGET)
    cmake_parse_arguments(ARG "" "TITLE;VERSION;COMPANY" "" ${ARGN})
    get_target_property(files ${TARGET} NT_PACKAGE_FILES)
    if(NOT files)
        set(files)
    endif()
    list(APPEND files ${NT_ENGINE_DIR}/../THIRD_PARTY_NOTICES.txt)
    set(stage ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}Package)
    if(NT_PLATFORM STREQUAL "Web")
        find_program(NT_LLVM_STRIP llvm-strip REQUIRED)
        get_target_property(parts ${TARGET} NT_PACKAGE_PARTS)
        set(copy_parts)
        if(parts)
            foreach(folder IN LISTS parts)
                get_filename_component(name ${folder} NAME)
                list(APPEND copy_parts COMMAND ${CMAKE_COMMAND} -E copy_directory ${folder} ${stage}/${name})
            endforeach()
        endif()
        add_custom_target(${TARGET}_package
            COMMAND ${CMAKE_COMMAND} -E rm -rf ${stage}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${stage}
            COMMAND ${NT_LLVM_STRIP} --strip-all $<TARGET_FILE:${TARGET}> -o ${stage}/$<TARGET_FILE_NAME:${TARGET}> # debug information is most of it
            COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE_DIR:${TARGET}>/${TARGET}.js ${files} ${stage}
            COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE_DIR:${TARGET}>/${TARGET}.html ${stage}/index.html
            ${copy_parts}
            COMMENT "The files for the server are in ${stage}" VERBATIM)
        add_dependencies(${TARGET}_package ${TARGET} ${TARGET}_web)
        _nt_find_tool(Serve)
        add_custom_target(${TARGET}_serve
            COMMAND ${NT_TOOL_COMMAND} $<TARGET_FILE_DIR:${TARGET}> --open=${TARGET}.html
            COMMENT "Showing ${TARGET} in the browser" VERBATIM USES_TERMINAL)
        add_dependencies(${TARGET}_serve ${TARGET} ${TARGET}_web NtHostTools)
        return()
    endif()
    add_custom_target(${TARGET}_package
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${stage}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${stage}
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${TARGET}> ${files} ${stage}
        COMMAND NtPackage ${stage} ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}Setup.exe --id=${TARGET} "--name=${ARG_TITLE}" "--version=${ARG_VERSION}" "--company=${ARG_COMPANY}"
            --program=$<TARGET_FILE_NAME:${TARGET}> "--icon=$<TARGET_PROPERTY:${TARGET},NT_ICON>"
        COMMENT "Packing ${TARGET} for players" VERBATIM)
    add_dependencies(${TARGET}_package ${TARGET} NtPackage NtSetup)
endfunction()

# All engine modules that these targets are made of
function(_nt_engine_libraries OUT)
    set(open ${ARGN})
    set(found)
    while(open)
        list(POP_FRONT open item)
        if(NOT TARGET "${item}" OR NOT item MATCHES "^Nothonics")
            continue()
        endif()
        get_target_property(name ${item} ALIASED_TARGET)
        if(NOT name)
            set(name ${item})
        endif()
        get_target_property(type ${name} TYPE)
        if(name IN_LIST found OR NOT type MATCHES "STATIC_LIBRARY|INTERFACE_LIBRARY")
            continue()
        endif()
        list(APPEND found ${name})
        get_target_property(links ${name} INTERFACE_LINK_LIBRARIES)
        if(links)
            list(APPEND open ${links})
        endif()
    endwhile()
    set(static)
    foreach(name IN LISTS found)
        get_target_property(type ${name} TYPE)
        if(type STREQUAL "STATIC_LIBRARY")
            list(APPEND static ${name})
        endif()
    endforeach()
    set(${OUT} ${static} PARENT_SCOPE)
endfunction()

# nt_game_code(<name> <program> SOURCES ... [MODULES ...]): a library with a game's code, that <program> loads while it runs.
# It uses the engine that is in the program, so there is one of everything.
set(NT_GAME_CODE_SUPPORTED OFF CACHE INTERNAL "")
if(NT_PLATFORM STREQUAL "Windows" AND NOT MSVC AND NOT NT_SANITIZE)
    set(NT_GAME_CODE_SUPPORTED ON CACHE INTERNAL "")
endif()
function(nt_game_code NAME PROGRAM)
    cmake_parse_arguments(ARG "" "" "SOURCES;MODULES" ${ARGN})
    add_library(${NAME} MODULE ${ARG_SOURCES})
    set(modules Nothonics::Runtime)
    foreach(module IN LISTS ARG_MODULES)
        list(APPEND modules Nothonics::${module})
    endforeach()
    get_target_property(exports ${PROGRAM} ENABLE_EXPORTS)
    if(NOT exports)
        # The whole engine, because nobody knows what the code will need tomorrow
        _nt_engine_libraries(libraries ${modules})
        list(JOIN libraries "," names)
        set_target_properties(${PROGRAM} PROPERTIES ENABLE_EXPORTS ON LINK_LIBRARY_OVERRIDE "WHOLE_ARCHIVE,${names}")
        target_link_options(${PROGRAM} PRIVATE -Wl,--export-all-symbols)
    endif()
    foreach(module IN LISTS modules)
        target_link_libraries(${NAME} PRIVATE $<COMPILE_ONLY:${module}>)
    endforeach()
    target_link_libraries(${NAME} PRIVATE ${PROGRAM} Nothonics::CompilerOptions)
    target_compile_definitions(${NAME} PRIVATE NT_GAME_CODE=1)
    set_target_properties(${NAME} PROPERTIES PREFIX "" LIBRARY_OUTPUT_DIRECTORY $<TARGET_FILE_DIR:${PROGRAM}>)
endfunction()

function(nt_add_game NAME)
    cmake_parse_arguments(ARG "EDITOR" "TITLE;VERSION;COMPANY;COPYRIGHT;ICON;ASSETS" "SOURCES;HOST;SERVER;MODULES;PACKS;REFLECT" ${ARGN})
    # As in a GLOB, so that they are found among the sources however they are written
    foreach(files SOURCES HOST SERVER)
        set(whole)
        foreach(file IN LISTS ARG_${files})
            cmake_path(ABSOLUTE_PATH file)
            list(APPEND whole ${file})
        endforeach()
        set(ARG_${files} ${whole})
    endforeach()
    if(ARG_SERVER)
        list(REMOVE_ITEM ARG_SOURCES ${ARG_SERVER})
    endif()
    if(NOT ARG_TITLE)
        set(ARG_TITLE ${NAME})
    endif()
    if(NOT ARG_VERSION)
        set(ARG_VERSION 1.0.0)
    endif()
    list(TRANSFORM ARG_PACKS APPEND Pack)
    list(APPEND ARG_MODULES ${ARG_PACKS})
    set(modules ${ARG_MODULES})
    list(TRANSFORM ARG_MODULES PREPEND Nothonics::)
    set(programs ${NAME})
    if(ARG_HOST AND NT_GAME_CODE_SUPPORTED AND NOT CMAKE_BUILD_TYPE STREQUAL "Shipping")
        list(REMOVE_ITEM ARG_SOURCES ${ARG_HOST})
        add_executable(${NAME} ${ARG_HOST})
        nt_game_code(${NAME}Code ${NAME} SOURCES ${ARG_SOURCES} MODULES ${modules})
        target_compile_definitions(${NAME} PRIVATE "NT_GAME_CODE_FILE=\"${NAME}Code.dll\"")
        list(APPEND programs ${NAME}Code)
    else()
        list(REMOVE_ITEM ARG_SOURCES ${ARG_HOST})
        add_executable(${NAME} ${ARG_SOURCES} ${ARG_HOST})
    endif()
    target_link_libraries(${NAME} PRIVATE Nothonics::Runtime ${ARG_MODULES} Nothonics::CompilerOptions)
    foreach(program IN LISTS programs)
        target_compile_definitions(${program} PRIVATE "NT_GAME_TITLE=\"${ARG_TITLE}\"" "NT_GAME_VERSION=\"${ARG_VERSION}\"" "NT_GAME_PACKAGE=\"${NAME}.ntpak\"")
    endforeach()
    if(ARG_REFLECT)
        foreach(program IN LISTS programs)
            nt_reflect(${program} ${ARG_REFLECT})
        endforeach()
    endif()
    if(ARG_ASSETS)
        get_filename_component(assets ${ARG_ASSETS} ABSOLUTE)
        nt_cook_assets(${NAME} ${assets})
        # While a game is made, it reads the files as they are and sees changes at once.
        if(NT_PLATFORM STREQUAL "Windows")
            foreach(program IN LISTS programs)
                target_compile_definitions(${program} PRIVATE "$<$<NOT:$<CONFIG:Shipping>>:NT_GAME_ASSETS=\"${assets}\">")
            endforeach()
        endif()
    endif()
    nt_cook_pack_assets(${NAME} ${ARG_PACKS})
    nt_windows_resources(${NAME} ICON ${ARG_ICON} TITLE ${ARG_TITLE} VERSION ${ARG_VERSION} COMPANY ${ARG_COMPANY} COPYRIGHT ${ARG_COPYRIGHT})
    if(NT_PLATFORM STREQUAL "Web")
        nt_web_package(${NAME} TEST TITLE ${ARG_TITLE})
        if(NOT ARG_ICON)
            set(ARG_ICON ${NT_ENGINE_DIR}/Resources/Icon.png)
        endif()
        configure_file(${ARG_ICON} ${CMAKE_CURRENT_BINARY_DIR}/icon.png COPYONLY)
        set_property(TARGET ${NAME} APPEND PROPERTY NT_PACKAGE_FILES ${CMAKE_CURRENT_BINARY_DIR}/icon.png)
    elseif(NT_PLATFORM STREQUAL "Windows")
        # Players get no console window
        set_target_properties(${NAME} PROPERTIES WIN32_EXECUTABLE $<CONFIG:Shipping>)
        if(MSVC)
            target_link_options(${NAME} PRIVATE $<$<CONFIG:Shipping>:/ENTRY:mainCRTStartup>)
        endif()
    endif()
    nt_package_game(${NAME} TITLE ${ARG_TITLE} VERSION ${ARG_VERSION} COMPANY ${ARG_COMPANY})
    if(ARG_SERVER AND NOT NT_PLATFORM STREQUAL "Web")
        _nt_game_server(${NAME})
    endif()
    if(ARG_EDITOR AND NOT NT_PLATFORM STREQUAL "Web" AND NOT CMAKE_BUILD_TYPE STREQUAL "Shipping")
        _nt_game_editor(${NAME})
    endif()
endfunction()

# For nt_add_game: the editor with the code of the game in it.
macro(_nt_game_editor GAME)
    set(editor ${GAME}Editor)
    add_executable(${editor} ${ARG_SOURCES} ${NT_ENGINE_DIR}/Editor/Program/Main.cpp)
    target_link_libraries(${editor} PRIVATE Nothonics::Editor ${ARG_MODULES} Nothonics::CompilerOptions)
    target_compile_definitions(${editor} PRIVATE NT_EDITOR_GAME=1 "NT_GAME_TITLE=\"${ARG_TITLE}\"" "NT_GAME_VERSION=\"${ARG_VERSION}\"" "NT_GAME_PACKAGE=\"${GAME}.ntpak\"")
    if(ARG_REFLECT)
        nt_reflect(${editor} ${ARG_REFLECT})
    endif()
    if(ARG_ASSETS)
        target_compile_definitions(${editor} PRIVATE "NT_GAME_ASSETS=\"${assets}\"")
    endif()
    nt_windows_resources(${editor} ICON ${ARG_ICON} TITLE "${ARG_TITLE} Editor" VERSION ${ARG_VERSION} COMPANY ${ARG_COMPANY} COPYRIGHT ${ARG_COPYRIGHT})
endmacro()

# For nt_add_game: the same game without window and GPU, in a console.
macro(_nt_game_server GAME)
    set(server ${GAME}Server)
    add_executable(${server} ${ARG_SOURCES} ${ARG_SERVER})
    target_link_libraries(${server} PRIVATE Nothonics::Runtime ${ARG_MODULES} Nothonics::CompilerOptions)
    target_compile_definitions(${server} PRIVATE NT_GAME_SERVER=1 "NT_GAME_TITLE=\"${ARG_TITLE}\"" "NT_GAME_VERSION=\"${ARG_VERSION}\"" "NT_GAME_PACKAGE=\"${GAME}.ntpak\"")
    if(ARG_REFLECT)
        nt_reflect(${server} ${ARG_REFLECT})
    endif()
    set(package)
    if(ARG_ASSETS)
        target_compile_definitions(${server} PRIVATE "$<$<NOT:$<CONFIG:Shipping>>:NT_GAME_ASSETS=\"${assets}\">")
        add_dependencies(${server} ${GAME}_assets)
        set(package ${CMAKE_CURRENT_BINARY_DIR}/${GAME}.ntpak)
    endif()
    nt_windows_resources(${server} ICON ${ARG_ICON} TITLE "${ARG_TITLE} Server" VERSION ${ARG_VERSION} COMPANY ${ARG_COMPANY} COPYRIGHT ${ARG_COPYRIGHT})
    set(server_stage ${CMAKE_CURRENT_BINARY_DIR}/${server}Package)
    add_custom_target(${server}_package
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${server_stage}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${server_stage}
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${server}> ${package} ${NT_ENGINE_DIR}/../THIRD_PARTY_NOTICES.txt ${server_stage}
        COMMENT "The server is in ${server_stage}" VERBATIM)
    add_dependencies(${server}_package ${server})
endmacro()

# nt_add_game_test(<target> <arguments>...): runs the game as a test. Uses the GPU, so one at a time.
function(nt_add_game_test TARGET)
    if(CMAKE_BUILD_TYPE STREQUAL "Shipping")
        return()
    endif()
    if(NT_PLATFORM STREQUAL "Web")
        nt_add_web_test(${TARGET} ${TARGET} ARGS ${ARGN})
        if(NOT TEST ${TARGET})
            return()
        endif()
    else()
        add_test(NAME ${TARGET} COMMAND ${TARGET} ${ARGN})
        nt_test_environment(${TARGET})
        set_property(TEST ${TARGET} APPEND PROPERTY ENVIRONMENT "VK_LOADER_LAYERS_DISABLE=~implicit~")
    endif()
    nt_gpu_test(${TARGET})
endfunction()
