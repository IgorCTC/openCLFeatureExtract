#!/usr/bin/env python3
# 
import fnmatch
import os
import sys
import subprocess
import csv
import argparse

parser = argparse.ArgumentParser(description='Collect static kernel features for cl kernel files.')

parser.add_argument("-d", "--dataPath", type=str, help="Root folder with cl kernel files.", required=True)
parser.add_argument("-o", "--outputFile", type=str, help="Output file name for collected features.", required=True)
parser.add_argument("-l", "--libclcHome", type=str, help="Home directory of libclc.", required=True)

args = parser.parse_args()

srcDir = args.dataPath

kernels = []
for root, dirnames, filenames in os.walk(srcDir):
    for filename in fnmatch.filter(filenames, '*.cl'):
        kernels.append(os.path.join(root, filename))

print("Kernels found: ")
print(*kernels, sep="\n")

PROJECT_DIR = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
BUILD_DIR   = os.path.join(PROJECT_DIR, "build")


BITCODE_OUT = "temp/out.bc"
FEATURE_OUT = "temp/feature_out.csv"
OPENCL_INCLUDE = os.path.abspath(os.path.join(args.libclcHome, "generic/include/clc/clc.h"))
LIBDIR         = os.path.abspath(os.path.join(args.libclcHome, "generic/include"))

KERNEL_HEADER_FILE = "temp/kernel.h"
KERNEL_HEADER = """
#ifndef ADDRESS_SPACE_H
#define ADDRESS_SPACE_H

#define __local __attribute__((address_space(1)))
#define __global __attribute__((address_space(2)))

#endif
"""

CLANG_EXTRA_ARGS = "-w"
def cmake_configure_for_kernel(kernel_path, bc_out_path):
    kernel_definitions = [
        "OPENCL_VERSION",
        "REAL=float",
        "BLOCK_SIZE=16",
    ]
    
    cmake_cmd = [
        "cmake",
        "-S", PROJECT_DIR,
        "-B", BUILD_DIR,
        f"-DINPUT_PATH={os.path.abspath(kernel_path)}",
        f"-DBC_PATH={os.path.abspath(bc_out_path)}",
        f"-DLL_PATH=",
        f"-DOPENCL_INCLUDE={OPENCL_INCLUDE}",
        f"-DLIBDIR={LIBDIR}",
        f"-DKERNEL_DEFINITIONS={';'.join(kernel_definitions)}",
        f"-DCLANG_EXTRA_ARGS={CLANG_EXTRA_ARGS}",
    ]
    print("\n\n############################### CONFIGURING:\n" + " ".join(cmake_cmd) + "\n################################")
    subprocess.run(cmake_cmd, check=True)


def make_compile_kernel():
    make_cmd = ["make", "-C", BUILD_DIR, "gen_bc"]
    print("\n\n############################### COMPILING:\n" + " ".join(make_cmd) + "\n################################")
    subprocess.run(make_cmd, check=True)

with open(KERNEL_HEADER_FILE, 'a+') as f:
    f.seek(0);
    f.write(KERNEL_HEADER)

features = dict()
feature_head = None

for kernel in kernels:
    cmake_configure_for_kernel(kernel, BITCODE_OUT)
    try:
        make_compile_kernel()
        cmd = "./objects/oclFeatureExt.out -f %s -o %s" % (BITCODE_OUT, FEATURE_OUT)
        print("\n\n######################## GETTING FEATURES:\n" + cmd + "\n################################")
        p = subprocess.Popen(cmd, stderr=subprocess.STDOUT, shell=True)
        p.wait()
        
        with open(FEATURE_OUT, 'a+') as csvfile:
            csvfile.seek(0);
            csvreader = csv.reader(csvfile)
            print("LEU O CSVREADER")
    
            header = True
            for row in csvreader:
                print("ENTROU CSVREADER")
                if header:
                    header = False
                    if feature_head is None:
                        feature_head = ['kernel'] + row
                    continue
    
                features[kernel] = [kernel] + row
    except:
        print(f"Erro de compilação para o arquivo {kernel}")
        os.remove(BITCODE_OUT)
        os.remove(FEATURE_OUT)
        os.remove(KERNEL_HEADER_FILE)
        
print("\n\n############################### CLEANUP ################################")
os.remove(BITCODE_OUT)
os.remove(FEATURE_OUT)
os.remove(KERNEL_HEADER_FILE)

print("\n\n####################### SAVING FEATURES ################################")

with open(args.outputFile, 'w') as f:
    writer = csv.writer(f)
    if feature_head is not None:
        writer.writerow(feature_head)
    else:
        print("feature_head tá como none não escreveu")
    for values in features.values():
        writer.writerow(values)

print(str(len(features)) + " feature vectors written to: " + args.outputFile)