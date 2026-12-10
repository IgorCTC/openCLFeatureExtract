g++ -Wall -std=c++17 -Iinclude $(llvm-config --cxxflags) -fexceptions src/execute_runtime.cpp -o feature_extractor $(llvm-config --ldflags --libs core irreader support analysis --system-libs)
