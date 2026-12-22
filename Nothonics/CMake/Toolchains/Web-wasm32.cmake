# Web, 32-bit WebAssembly (runs in every browser with WebAssembly SIMD).
set(CMAKE_SYSTEM_PROCESSOR wasm32)
set(NT_WASM_TRIPLE wasm32-unknown-unknown)
include(${CMAKE_CURRENT_LIST_DIR}/Web-wasm.cmake)
