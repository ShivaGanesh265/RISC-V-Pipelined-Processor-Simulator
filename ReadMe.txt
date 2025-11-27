Ensure you have the following installed:

C++ Compiler: GCC or Clang (supporting C++17).
CMake: For build automation.
Make/Ninja: Build system backend (e.g., MinGW on Windows).

I used MinGW.




Create Build Directory:
mkdir build
cd build
mkdir vm_state




Configure and Compile:
cmake .. -G "MinGW Makefiles"
cmake --build .




Assemble:
 ./vm.exe --assemble ../examples/test_my_hazard.s




Run config:
g++ config_runner.cpp -o launcher.exe




Running the Simulator:
From the build directory:

	./launcher.exe <path_to_assembly_file.s>




Execution Modes:
Once launched, you will see a menu with the following modes:

0	Single-Cycle (Baseline): Executes 1 instruction per cycle.
1	Basic Pipeline: No hazard handling (will fail on dependencies).
2	Stall Only: Detects hazards and inserts NOPs (bubbles). Safe but slow.
3	Forwarding: Bypasses register file to solve hazards. High performance.
4	Static Prediction: Assumes "Not Taken". Flushes on misprediction.
5	Dynamic Prediction: Uses 1-bit BHT to predict branches. Best for loops.
6	CUSTOM: Allows full Mix-and-Match of architectural features.





Custom Mode 6:

When you select Mode 6, the launcher will ask the following questions:

Enable Forwarding?

0: Use Stalling Logic (Wait for WB).

1: Use Forwarding Logic (Bypass from EX/MEM).

Enable Branch Prediction?

0: Flush pipeline whenever a branch is taken.

1: Enable Prediction logic.

Use Dynamic Predictor? (Only if Prediction is Enabled)

0: Static (Always Not Taken).

1: Dynamic (1-bit History Table).

Cache Associativity?

1: Direct Mapped.

2: 2-Way Set Associative.

4: 4-Way Set Associative.

Cache Replacement Policy?

0: LRU (Least Recently Used).

1: FIFO (First-In, First-Out).

2: Random.





Project Structure:

src/main.cpp: Entry point for the VM simulator.

src/vm/rvss/JustPipeline.cpp: Main pipeline stage logic.

src/vm/rvss/Forwarding.cpp: Forwarding unit implementation.

src/vm/rvss/StallOnly.cpp: Hazard detection unit.

src/vm/cache/cache.cpp: L1 Cache logic (LRU/FIFO).

config_runner.cpp: Source code for the Interactive Launcher.



Authors:

Shiva Ganesh Adepu
Rupesh Devarapalli




