# Web, 64-bit WebAssembly (memory64: Chromium 133+, Firefox 134+).
set(CMAKE_SYSTEM_PROCESSOR wasm64)
set(NT_WASM_TRIPLE wasm64-unknown-unknown)
include(${CMAKE_CURRENT_LIST_DIR}/Web-wasm.cmake)
