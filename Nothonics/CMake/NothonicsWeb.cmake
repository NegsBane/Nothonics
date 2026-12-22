# Web packaging and browser tests.
#
# nt_web_package(<target> [TEST])
#   After <target>.wasm links, writes next to it:
#     <target>.js         ES module loader (loadNothonics) that fetches and instantiates the .wasm
#     <target>.d.ts       TypeScript definitions for the loader and the module's exports
#     <target>.html       a page that runs the module and shows its console output
#     <target>.test.html  (TEST) a self-contained page with the .wasm embedded, runnable from file://
#
# nt_add_web_test(<name> <target> [JUNIT] [ARGS <argument>...])
#   Registers a CTest test that opens <target>.test.html in a headless Chromium-based browser
#   (Edge or Chrome) and passes if the module's exit code is 0. JUNIT: a test program, which can write a report.

set(_NT_WEB_DIR ${CMAKE_CURRENT_LIST_DIR}/Web CACHE INTERNAL "Web packaging templates")

if(NT_PLATFORM STREQUAL "Web")
    set(_nt_program_files_x86 "ProgramFiles(x86)")
    find_program(NT_HEADLESS_BROWSER
        NAMES msedge chrome google-chrome google-chrome-stable chromium chromium-browser
        PATHS
            "$ENV{${_nt_program_files_x86}}/Microsoft/Edge/Application"
            "$ENV{ProgramFiles}/Microsoft/Edge/Application"
            "$ENV{ProgramFiles}/Google/Chrome/Application"
            "$ENV{LOCALAPPDATA}/Google/Chrome/Application")
    if(NOT NT_HEADLESS_BROWSER)
        message(WARNING "Nothonics: no Edge/Chrome/Chromium found; Web tests will not be registered")
    endif()
endif()

function(nt_web_package TARGET)
    cmake_parse_arguments(ARG "TEST" "TITLE" "" ${ARGN})
    set(test_flag OFF)
    if(ARG_TEST)
        set(test_flag ON)
    endif()
    if(NT_ARCH STREQUAL "wasm64")
        set(wasm64 true)
    else()
        set(wasm64 false)
    endif()
    if(NT_WEB_THREADS)
        set(threads true)
    else()
        set(threads false)
    endif()
    set_target_properties(${TARGET} PROPERTIES SUFFIX ".wasm")

    # A custom command (not POST_BUILD) so that editing the loader or its feature files also
    # repackages without relinking.
    file(GLOB templates CONFIGURE_DEPENDS ${_NT_WEB_DIR}/*.js ${_NT_WEB_DIR}/*.in ${_NT_WEB_DIR}/*.d.ts
        ${_NT_WEB_DIR}/Features/*.js)
    set(outputs ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.web-stamp)
    add_custom_command(
        OUTPUT ${outputs}
        COMMAND ${CMAKE_COMMAND}
            -DWASM=$<TARGET_FILE:${TARGET}>
            -DNAME=${TARGET}
            -DTEMPLATES=${_NT_WEB_DIR}
            -DTEST=${test_flag}
            "-DTITLE=${ARG_TITLE}"
            -DWASM64=${wasm64}
            -DTHREADS=${threads}
            -DMEMORY_INITIAL=${NT_WASM_SHARED_MEMORY_INITIAL_PAGES}
            -DMEMORY_MAXIMUM=${NT_WASM_SHARED_MEMORY_MAXIMUM_PAGES}
            -P ${_NT_WEB_DIR}/WebPackage.cmake
        COMMAND ${CMAKE_COMMAND} -E touch ${outputs}
        DEPENDS ${TARGET} $<TARGET_FILE:${TARGET}> ${templates} ${_NT_WEB_DIR}/WebPackage.cmake
        COMMENT "Packaging ${TARGET} for the Web"
        VERBATIM)
    add_custom_target(${TARGET}_web ALL DEPENDS ${outputs})
endfunction()

function(nt_add_web_test NAME TARGET)
    cmake_parse_arguments(ARG "JUNIT" "" "ARGS" ${ARGN})
    set(junit "")
    if(ARG_JUNIT)
        set(junit -DJUNIT=${TARGET})
    endif()
    list(JOIN ARG_ARGS "&" query)
    if(NOT NT_HEADLESS_BROWSER)
        return()
    endif()
    add_test(NAME ${NAME}
        COMMAND ${CMAKE_COMMAND}
            -DBROWSER=${NT_HEADLESS_BROWSER}
            -DPAGE=$<TARGET_FILE_DIR:${TARGET}>/${TARGET}.test.html
            "-DQUERY=${query}"
            ${junit}
            -DPROFILE=${CMAKE_BINARY_DIR}/browser-profile/${NAME}
            -P ${_NT_WEB_DIR}/RunWebTest.cmake)
endfunction()
