cmake_minimum_required(VERSION 3.13)
project(oclFeatureExt)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-g)
add_compile_definitions(DEBUG)

find_package(LLVM REQUIRED CONFIG)
message(STATUS "LLVM ${LLVM_PACKAGE_VERSION} encontrado em: ${LLVM_DIR}")

separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND ${LLVM_DEFINITIONS})
add_definitions(${LLVM_DEFINITIONS_LIST})

include_directories(SYSTEM ${LLVM_INCLUDE_DIRS})
include_directories(include)

llvm_map_components_to_libnames(LLVM_LIBS core irreader support analysis)

execute_process(
    COMMAND ${LLVM_TOOLS_BINARY_DIR}/llvm-config --system-libs
    OUTPUT_VARIABLE LLVM_SYSTEM_LIBS_STR
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
separate_arguments(LLVM_SYSTEM_LIBS_LIST NATIVE_COMMAND "${LLVM_SYSTEM_LIBS_STR}")

add_executable(oclFeatureExt src/oclFeatureExt.cpp)
target_compile_options(oclFeatureExt PRIVATE
    -Wall
    -fexceptions
)

target_link_options(oclFeatureExt PRIVATE -Wall)

target_link_libraries(oclFeatureExt PRIVATE
    ${LLVM_LIBS}
    ${LLVM_SYSTEM_LIBS_LIST}
)

set_target_properties(oclFeatureExt PROPERTIES
    OUTPUT_NAME "oclFeatureExt"
    SUFFIX      ".out"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/src"
)

set(INPUT_PATH       "" CACHE STRING "Caminho do .cl de entrada")
set(BC_PATH          "" CACHE STRING "Caminho do .bc de saída")
set(LL_PATH          "" CACHE STRING "Caminho do .ll de saída")
set(OPENCL_INCLUDE   "" CACHE STRING "Cabeçalho clc.h do libclc")
set(LIBDIR           "" CACHE STRING "Diretório de includes do libclc")
set(FILE_PATH        "" CACHE STRING "Diretório específico do kernel")
set(MACRO_DEP        "" CACHE STRING "Macro opcional (-D<MACRO_DEP>)")
set(DREAL_TYPE       "" CACHE STRING "Tipo real opcional (-DREAL=<TIPO>)")
set(EXTRA_INCLUDES   "" CACHE STRING "Cabeçalhos extras (-include), separados por ';'")
set(CLANG_EXTRA_ARGS "" CACHE STRING "Flags extras do clang (ex.: -w)")

set(EXTRA_FLAGS "")

if(MACRO_DEP)
    list(APPEND EXTRA_FLAGS "-D${MACRO_DEP}")
endif()
if(DREAL_TYPE)
    list(APPEND EXTRA_FLAGS "-DREAL=${DREAL_TYPE}")
endif()
if(FILE_PATH)
    list(APPEND EXTRA_FLAGS "-I" "${FILE_PATH}")
endif()

set(EXTRA_INCLUDES_FLAGS "")
foreach(hdr IN LISTS EXTRA_INCLUDES)
    list(APPEND EXTRA_INCLUDES_FLAGS -include "${hdr}")
endforeach()

set(CLANG_EXTRA_ARGS_LIST "")
if(CLANG_EXTRA_ARGS)
    separate_arguments(CLANG_EXTRA_ARGS_LIST NATIVE_COMMAND "${CLANG_EXTRA_ARGS}")
endif()

set(CLANG_COMMON
    ${EXTRA_INCLUDES_FLAGS}
    -x cl
    -include "${OPENCL_INCLUDE}"
    -I        "${LIBDIR}"
    -DBLOCK_SIZE=16
    -Dcl_clang_storage_class_specifiers
    ${EXTRA_FLAGS}
    ${CLANG_EXTRA_ARGS_LIST}
    "${INPUT_PATH}"
)

add_custom_target(gen_bc
    COMMAND clang ${CLANG_COMMON} -o "${BC_PATH}" -emit-llvm -c -O3
    VERBATIM USES_TERMINAL
    COMMENT "Gerando ${BC_PATH}"
)

add_custom_target(gen_ll
    COMMAND clang ${CLANG_COMMON} -o "${LL_PATH}" -emit-llvm -S -O3
    VERBATIM USES_TERMINAL
    COMMENT "Gerando ${LL_PATH}"
)

add_custom_target(gen_kernels)
add_dependencies(gen_kernels gen_bc gen_ll)