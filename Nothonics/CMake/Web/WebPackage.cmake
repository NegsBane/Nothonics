# cmake -DWASM=<file.wasm> -DNAME=<target> -DTEMPLATES=<dir> -DTEST=<ON|OFF> -DTITLE=<text> -DWASM64=<true|false>
#       -P WebPackage.cmake
# Writes the loader, TypeScript definitions and HTML page(s) next to the .wasm. See NothonicsWeb.cmake.
# The loader is nothonics-loader.js followed by every Features/*.js file, in name order.

get_filename_component(out_dir ${WASM} DIRECTORY)
get_filename_component(wasm_file ${WASM} NAME)

file(READ ${TEMPLATES}/nothonics-loader.js loader)
file(GLOB features ${TEMPLATES}/Features/*.js)
list(SORT features)
foreach(feature IN LISTS features)
    file(READ ${feature} text)
    get_filename_component(feature_name ${feature} NAME)
    string(APPEND loader "\n// ---- ${feature_name} ----\n${text}")
endforeach()
string(REPLACE "@NT_WASM_FILE@" "${wasm_file}" loader "${loader}")
string(REPLACE "@NT_WASM64@" "${WASM64}" loader "${loader}")
string(REPLACE "@NT_WASM_THREADS@" "${THREADS}" loader "${loader}")
string(REPLACE "@NT_WASM_MEMORY_INITIAL@" "${MEMORY_INITIAL}" loader "${loader}")
string(REPLACE "@NT_WASM_MEMORY_MAXIMUM@" "${MEMORY_MAXIMUM}" loader "${loader}")
file(WRITE ${out_dir}/${NAME}.js "${loader}")

file(COPY_FILE ${TEMPLATES}/nothonics-loader.d.ts ${out_dir}/${NAME}.d.ts)

set(NT_NAME ${NAME})
if(TITLE) # a game, on the whole page
    set(NT_TITLE "${TITLE}")
    configure_file(${TEMPLATES}/game.html.in ${out_dir}/${NAME}.html @ONLY)
else()
    configure_file(${TEMPLATES}/page.html.in ${out_dir}/${NAME}.html @ONLY)
endif()

if(TEST)
    file(READ ${WASM} NT_WASM_HEX HEX)
    set(NT_LOADER "${loader}")
    configure_file(${TEMPLATES}/test.html.in ${out_dir}/${NAME}.test.html @ONLY)
endif()
