# cmake -DPROFDATA=<llvm-profdata> -DRAW_DIR=<dir> -DOUTPUT=<file.profdata> -P PgoMerge.cmake
# Merges the raw profiles recorded by a training run.

file(GLOB raw_profiles ${RAW_DIR}/*.profraw)
if(NOT raw_profiles)
    message(FATAL_ERROR "PGO: no .profraw files in ${RAW_DIR}; did the training run complete?")
endif()
get_filename_component(output_dir ${OUTPUT} DIRECTORY)
file(MAKE_DIRECTORY ${output_dir})
execute_process(COMMAND ${PROFDATA} merge -o ${OUTPUT} ${raw_profiles} RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "PGO: llvm-profdata merge failed")
endif()
message(STATUS "PGO: wrote ${OUTPUT}")
