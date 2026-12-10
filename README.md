# OpenCL Kernel Static Feature Extractor
Forked from https://github.com/vsee/openCLFeatureExtract

This program can extract static code features such as *number of basic blocks* or *number of compute operations* from LLVM bitcode. the intend of this fork is to optimize the collection of static code features of multiple OpenCL kernels to generate training data for machine learning models.

## Feature Extraction Approach

Rather than walking the abstract syntax tree of an OpenCL kernel to collect feature statistics, this program uses *llvm's* C frontend *clang* to translate an OpenCL C file into llvm [bit code](http://llvm.org/docs/BitCodeFormat.html). With *llvm's* [bit code reader API](https://llvm.org/doxygen/BitcodeReader_8h.html) the generated code is then parsed and evaluated.

#### Extracted Features (23)
* Problem Data Size
* Return Instructions
* Branch Instructions
* Memory Allocations
* Memory Loads
* Memory Stores
* Float Multiplications
* Integer Multiplications
* Float Divisions
* Integer Divisions
* Condition Checks
* Float Additions
* Integer Additions
* Float Subtracions
* Function Calls
* Functions
* Blocks of Instructions
* Total Instructions
* Total Float Operations
* Total Integer Operations
* Loop Operations
* Loops

#### Detailed Steps

1. Get OpenCL C kernel file (.cl) from target program.
2. Instrument kernel file with necessary macros to mark global and local memory accesses.

    ```
    #define __global __attribute__((address_space(1)))   
    #define __local __attribute__((address_space(2))) 
    int get_global_id(int index);
    ```

- Kernels must be provided inside the res/Kernels folder
## Compilation
### Script
3. Simply run the `exec.sh <kernel name>` script for extracting from one kernel, or the `get_full_resuls.sh` script for extracting all kernels along the project using the python script collectKernelFeatures, Both Executions rely on CMakeLists and Makefile 
- Results are stored in res/data

### Manual
4. Compile the kernel to llvm bit code using clang and [libclc](https://github.com/llvm-mirror/libclc) header files (pull submodule ```extern/libclc```). This project was tested for llvm 10 and clang version 10.0.1.

    LLVM Bitcode:
    
    ```
    $ cd res/kernelSample/
    $ clang -include ../../extern/libclc/generic/include/clc/clc.h -I ../../extern/libclc/generic/include/ -DBLOCK_SIZE=16 -Dcl_clang_storage_class_specifiers nw.cl -o nw.bc -emit-llvm -c -O3 -x cl
    ```

    LLVM Assembly:
     
    ```
    $ cd res/kernelSample/
    $ clang -include ../../extern/libclc/generic/include/clc/clc.h -I ../../extern/libclc/generic/include/ -DBLOCK_SIZE=16 -Dcl_clang_storage_class_specifiers nw.cl -o nw.ll -emit-llvm -S -O3 -x cl
    ```
    
5. Use LLVM bitcode reader to parse LLVM bc file and extract features using library calls.

#### Example

- Build the feature extractor with make (make sure required llvm binaries are in search path)

    ``` $ make ```

- Execute it
    ```
    $ ./oclFeatureExt.out -f ./res/kernelSample/nw.bc -o features.csv
    Bitcode file loaded: ./res/kernelSample/nw.bc
    Bitcode parsed successfully!
    
    ###############################
    #Functions: 6
    #Basic Blocks: 23
    
    #Bin Ops: 198
    #Bit Bin Ops: 20
    #Vec Ops: 0
    #Agg Ops: 0
    #Load Ops: 86
    #Store Ops: 74
    #Other Ops: 273
    
    #Global Mem Access: 90
    #Local Mem Access: 70
    #Private Mem Access: 0
    -------------------------------------------
    #Total Ops: 651
    
    Writing to file: features.csv
    ```