#include "vm/rvss/rvss_vm.h"
#include <iostream>
#include <iomanip>

void RVSSVM::RunConfigurable() {
    // Reset registers
    if_id_reg.valid = false; next_if_id_reg.valid = false;
    id_ex_reg.valid = false; next_id_ex_reg.valid = false;
    ex_mem_reg.valid = false; next_ex_mem_reg.valid = false;
    mem_wb_reg.valid = false; next_mem_wb_reg.valid = false;

    // Reset control signals
    stall_signal_ = false;
    flush_signal_ = false;
    branch_flag_ = false;
    instructions_retired_ = 0;
    cycle_s_ = 0;
    total_stalls_ = 0;
    total_flushes_ = 0;
    program_counter_ = 0;
    total_branches_ = 0;
    total_branch_misses_ = 0;

    // Reset the BHT
    if (use_dynamic_predictor_) {
        for (int i = 0; i < BHT_SIZE; ++i) BHT[i] = 0;
    }

    std::cout << "Configurable Pipeline(Independent modes):" << std::endl;
    std::cout << " > Forwarding: " << (enable_forwarding_ ? "ON" : "OFF") << std::endl;
    std::cout << " > Branch Pred: " << (enable_branch_prediction_ ? (use_dynamic_predictor_ ? "Dynamic" : "Static") : "Static") << std::endl;

    while (!stop_requested_ && (program_counter_ < program_size_ || if_id_reg.valid || id_ex_reg.valid || ex_mem_reg.valid || mem_wb_reg.valid)) {

        // Hazard detection
        if (enable_forwarding_) {
            CheckLoadUseHazard(); // Check only for Load-Use hazards
        } else {
            CheckHazard(); // Check for any data hazard (Only stalling)
        }

        WriteBackStage();
        MemoryStage();

        // If forwarding mode is enabled then forward
        if (enable_forwarding_) {
            SolveForwarding(); // Bypass registers if data is ready
        }

        // checking the bool for branching 
        if (enable_branch_prediction_) {
            if (use_dynamic_predictor_) {
                UpdatePredictorDynamic(); // Use BHT logic
            } else {
                UpdatePredictorStatic();  // Use Static logic
            }
        } else {
            UpdatePredictorStatic();  // Assume Not Taken
        }

        if (flush_signal_) {
            // Misprediction, flush ID and Fetch
            next_id_ex_reg.valid = false; 
            next_if_id_reg.valid = false;
            stall_signal_ = false; 
        } 
        else if (stall_signal_) {
            // Insert bubble
            next_id_ex_reg.valid = false; 
            next_id_ex_reg.reg_write = false; 
            next_id_ex_reg.mem_write = false;
            next_id_ex_reg.mem_read = false; 
            next_id_ex_reg.branch = false;
            
            total_stalls_++;
        } 
        else {
            DecodeStage();
        }

        if (stall_signal_) {
             next_if_id_reg = if_id_reg; // freezing the fetch if stall is detected
        } 
        else {
             if (enable_branch_prediction_ && use_dynamic_predictor_) {
                PredictFetchDynamic(); // Fetch using BHT
             } else {
                PredictFetchStatic();  // Fetch assuming Not Taken
             }
        }

        // Updating the registers
        mem_wb_reg = next_mem_wb_reg;
        ex_mem_reg = next_ex_mem_reg;
        id_ex_reg  = next_id_ex_reg;
        if_id_reg  = next_if_id_reg;

        cycle_s_++;
    }
    PrintStats();
}