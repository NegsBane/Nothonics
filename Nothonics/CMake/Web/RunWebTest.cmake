# cmake -DBROWSER=<msedge|chrome> -DPAGE=<file.test.html> -DPROFILE=<dir> [-DQUERY=<arg&arg...>] [-DJUNIT=<name>] -P RunWebTest.cmake
# Opens a self-contained test page in a headless browser, prints the module's output and fails
# unless it reports exit code 0. If the environment has NT_JUNIT_FOLDER, a page of tests (JUNIT) also leaves
# <name>.xml there.

file(TO_CMAKE_PATH "${PAGE}" page)
if(page MATCHES "^/")
    set(url "file://${page}")
else()
    set(url "file:///${page}")
endif()
if(JUNIT AND NOT "$ENV{NT_JUNIT_FOLDER}" STREQUAL "")
    if(QUERY)
        string(APPEND QUERY "&")
    endif()
    string(APPEND QUERY "--junit=page")
endif()
if(QUERY)
    string(APPEND url "?${QUERY}") # command-line arguments, as on the normal page
endif()

if(NOT TIMEOUT)
    set(TIMEOUT 300) # seconds
endif()
# More arguments for the browser, such as --use-webgpu-adapter=swiftshader where there is no GPU.
separate_arguments(more_arguments NATIVE_COMMAND "$ENV{NT_BROWSER_ARGUMENTS}")

execute_process(
    COMMAND "${BROWSER}"
        --headless
        --no-sandbox
        --no-first-run
        --disable-extensions
        --autoplay-policy=no-user-gesture-required
        # SharedArrayBuffer for the threaded build: test pages are file:// URLs, which cannot be
        # cross-origin isolated. Real deployments send the COOP/COEP headers instead.
        --enable-features=SharedArrayBuffer
        # WebGPU for the RHI tests (real GPU when the machine has one).
        --enable-unsafe-webgpu
        # Laptops: the GPU that the engine asks for. Browsers ignore the request and take the integrated one.
        --force-high-performance-gpu
        "--user-data-dir=${PROFILE}"
        # What the page prints also goes to stderr, which shows how far one came that hangs.
        --enable-logging=stderr
        ${more_arguments}
        --dump-dom
        "${url}"
    OUTPUT_VARIABLE dom
    ERROR_VARIABLE browser_errors
    RESULT_VARIABLE browser_result
    TIMEOUT ${TIMEOUT})

string(FIND "${dom}" "<pre id=\"output\">" start)
string(FIND "${dom}" "</pre>" end)
if(start EQUAL -1 OR end EQUAL -1)
    string(LENGTH "${browser_errors}" length)
    if(length GREATER 6000)
        math(EXPR start "${length} - 6000")
        string(SUBSTRING "${browser_errors}" ${start} -1 browser_errors)
    endif()
    message("${browser_errors}")
    message(FATAL_ERROR "No test output in the page (browser exit ${browser_result}). Above is the last that it printed.")
endif()
math(EXPR start "${start} + 17")
math(EXPR length "${end} - ${start}")
string(SUBSTRING "${dom}" ${start} ${length} output)
string(REPLACE "&lt;" "<" output "${output}")
string(REPLACE "&gt;" ">" output "${output}")
string(REPLACE "&quot;" "\"" output "${output}")
string(REPLACE "&amp;" "&" output "${output}")
string(FIND "${output}" "NT_JUNIT_BEGIN\n" report_start)
string(FIND "${output}" "NT_JUNIT_END" report_end)
if(NOT report_start EQUAL -1 AND report_end GREATER report_start)
    math(EXPR report_text "${report_start} + 15")
    math(EXPR report_length "${report_end} - ${report_text}")
    string(SUBSTRING "${output}" ${report_text} ${report_length} report)
    file(WRITE "$ENV{NT_JUNIT_FOLDER}/${JUNIT}.xml" "${report}")
    math(EXPR report_end "${report_end} + 13")
    string(SUBSTRING "${output}" 0 ${report_start} before)
    string(SUBSTRING "${output}" ${report_end} -1 after)
    set(output "${before}${after}")
endif()
message("${output}")

if(NOT output MATCHES "NT_EXIT_CODE=(-?[0-9]+)")
    message(FATAL_ERROR "The test page did not finish (no exit code reported)")
endif()
if(NOT CMAKE_MATCH_1 EQUAL 0)
    message(FATAL_ERROR "Exit code ${CMAKE_MATCH_1}")
endif()
