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
separate_arguments(
  LLVM_SYSTEM_LIBS_LIST NATIVE_COMMAND
  "${LLVM_SYSTEM_LIBS_STR}"
)

add_executable(oclCompileBitcode src/Compiler.cpp)
add_executable(oclWriteData src/write_data.cpp)
add_executable(oclFeatureExt src/oclFeatureExt.cpp)
add_executable(oclExecute src/execute.cpp)

target_compile_options(
  oclFeatureExtRuntime 
  PRIVATE 
  -Wall 
  -Wextra 
  -Werror=return-type 
  -fexceptions)
target_link_libraries(
  oclFeatureExtRuntime 
  PRIVATE ${LLVM_LIBS} ${LLVM_SYSTEM_LIBS_LIST})
set_target_properties(oclFeatureExtRuntime PROPERTIES
  SUFFIX ".out"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/src")
  
target_compile_options(oclFeatureExt PRIVATE
    -Wall
    -fexceptions
    -Wextra
    -Werror=return-type
)
target_compile_definitions(oclFeatureExtRuntime PRIVATE
  OCLFE_SUPPRESS_KERNEL_WARNINGS=$<BOOL:${SUPPRESS_KERNEL_WARNINGS}>)
  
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
find_program(CLANG_EXECUTABLE NAMES clang)

if(NOT CLANG_EXECUTABLE)
  message(FATAL_ERROR
    "clang não encontrado. Instale o clang ou defina CLANG_EXECUTABLE."
  )
endif()

set(OPENCL_BLOCK_SIZE "16" CACHE STRING
    "Valor padrão da macro BLOCK_SIZE")

set(OPENCL_OPT_LEVEL "3" CACHE STRING
    "Nível de otimização do clang para gerar .bc/.ll")

set(OPENCL_STD "" CACHE STRING
    "Padrão OpenCL, por exemplo CL1.2 ou CL2.0")

set(OPENCL_TARGET_TRIPLE "" CACHE STRING
    "Tripla alvo do clang, por exemplo spir64")

set(KERNEL_DEFINITIONS "" CACHE STRING
    "Macros separadas por ';'. Ex.: REAL=float;OPENCL_VERSION;DIM=3")

set(KERNEL_INCLUDE_DIRS "" CACHE STRING
    "Diretórios de include (-I) para os kernels")

set(KERNEL_FORCE_INCLUDES "" CACHE STRING
    "Headers incluídos compulsoriamente (-include)")

if(MACRO_DEP)
  list(APPEND KERNEL_DEFINITIONS "${MACRO_DEP}")
endif()

set(HAS_REAL FALSE)
foreach(def IN LISTS KERNEL_DEFINITIONS)
  if(def MATCHES "^REAL=")
    set(HAS_REAL TRUE)
  endif()
endforeach()

if(DREAL_TYPE AND NOT HAS_REAL)
  list(APPEND KERNEL_DEFINITIONS "REAL=${DREAL_TYPE}")
endif()

if(FILE_PATH)
  list(APPEND KERNEL_INCLUDE_DIRS "${FILE_PATH}")
endif()

if(LIBDIR)
  list(APPEND KERNEL_INCLUDE_DIRS "${LIBDIR}")
endif()

if(OPENCL_INCLUDE)
  list(APPEND KERNEL_FORCE_INCLUDES "${OPENCL_INCLUDE}")
endif()

if(EXTRA_INCLUDES)
  list(APPEND KERNEL_FORCE_INCLUDES ${EXTRA_INCLUDES})
endif()

set(HAS_BLOCK_SIZE FALSE)
foreach(def IN LISTS KERNEL_DEFINITIONS)
  if(def MATCHES "^BLOCK_SIZE=")
    set(HAS_BLOCK_SIZE TRUE)
  endif()
endforeach()

if(NOT HAS_BLOCK_SIZE)
  list(APPEND KERNEL_DEFINITIONS "BLOCK_SIZE=${OPENCL_BLOCK_SIZE}")
endif()

list(APPEND KERNEL_DEFINITIONS "cl_clang_storage_class_specifiers")

set(KERNEL_CLANG_ARGS "")

if(OPENCL_TARGET_TRIPLE)
  list(APPEND KERNEL_CLANG_ARGS -target "${OPENCL_TARGET_TRIPLE}")
endif()

list(APPEND KERNEL_CLANG_ARGS -x cl)

if(OPENCL_STD)
  list(APPEND KERNEL_CLANG_ARGS -cl-std=${OPENCL_STD})
endif()

foreach(hdr IN LISTS KERNEL_FORCE_INCLUDES)
  if(hdr)
    if(NOT EXISTS "${hdr}")
      message(FATAL_ERROR "KERNEL_FORCE_INCLUDES não existe: ${hdr}")
    endif()
    list(APPEND KERNEL_CLANG_ARGS -include "${hdr}")
  endif()
endforeach()

foreach(dir IN LISTS KERNEL_INCLUDE_DIRS)
  if(dir)
    list(APPEND KERNEL_CLANG_ARGS -I "${dir}")
  endif()
endforeach()

foreach(def IN LISTS KERNEL_DEFINITIONS)
  if(def)
    list(APPEND KERNEL_CLANG_ARGS -D${def})
  endif()
endforeach()

if(CLANG_EXTRA_ARGS) 
  separate_arguments(CLANG_EXTRA_ARGS_LIST NATIVE_COMMAND "${CLANG_EXTRA_ARGS}")
  list(APPEND KERNEL_CLANG_ARGS ${CLANG_EXTRA_ARGS_LIST})
endif()

option(SUPPRESS_KERNEL_WARNINGS
       "Suprime todos os warnings do clang ao compilar kernels .cl (recomendado no modo -d)"
       OFF)

set(KERNEL_WARN_FLAGS "")
if(SUPPRESS_KERNEL_WARNINGS)
  list(APPEND KERNEL_WARN_FLAGS -w)                 # inibe todos os warnings
  list(APPEND KERNEL_WARN_FLAGS -fno-diagnostics-color)  # log limpo em arquivo/CI
endif()

if(INPUT_PATH AND NOT EXISTS "${INPUT_PATH}")
  message(FATAL_ERROR "INPUT_PATH não existe: ${INPUT_PATH}")
endif()

if(INPUT_PATH AND BC_PATH)
  get_filename_component(BC_DIR "${BC_PATH}" DIRECTORY)

  add_custom_command(
    OUTPUT "${BC_PATH}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${BC_DIR}"
    COMMAND ${CLANG_EXECUTABLE}
            ${KERNEL_CLANG_ARGS}
            "${INPUT_PATH}"
            -o "${BC_PATH}"
            -emit-llvm
            -c
            -O${OPENCL_OPT_LEVEL}
    DEPENDS "${INPUT_PATH}" ${KERNEL_FORCE_INCLUDES}
    VERBATIM
    COMMAND_EXPAND_LISTS
    COMMENT "Gerando bitcode: ${BC_PATH}"
  )

  add_custom_target(gen_bc DEPENDS "${BC_PATH}")
endif()

if(INPUT_PATH AND LL_PATH)
  get_filename_component(LL_DIR "${LL_PATH}" DIRECTORY)

  add_custom_command(
    OUTPUT "${LL_PATH}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${LL_DIR}"
    COMMAND ${CLANG_EXECUTABLE}
            ${KERNEL_CLANG_ARGS}
            "${INPUT_PATH}"
            -o "${LL_PATH}"
            -emit-llvm
            -S
            -O${OPENCL_OPT_LEVEL}
    DEPENDS "${INPUT_PATH}" ${KERNEL_FORCE_INCLUDES}
    VERBATIM
    COMMAND_EXPAND_LISTS
    COMMENT "Gerando LLVM IR: ${LL_PATH}"
  )

  add_custom_target(gen_ll DEPENDS "${LL_PATH}")
endif()

add_custom_target(gen_kernels)

if(TARGET gen_bc)
  add_dependencies(gen_kernels gen_bc)
endif()

if(TARGET gen_ll)
  add_dependencies(gen_kernels gen_ll)
endif()
