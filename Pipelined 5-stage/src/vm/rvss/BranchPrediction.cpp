#include "vm/rvss/rvss_vm.h"
#include "utils.h"
#include "globals.h"
#include <iostream>
#include <iomanip>

// Put Jal to always taken (As its true), others as always not taken.
void RVSSVM::PredictFetchStatic() {
    if (program_counter_ >= program_size_) {
        next_if_id_reg.valid = false;
        next_if_id_reg.instruction = 0; 
        return;
    }

    uint32_t instr = memory_controller_.ReadWord(program_counter_);
    uint64_t current_pc = program_counter_;
    // static prediction, not taken
    uint64_t predicted_pc = current_pc + 4;
    uint8_t opcode = instr & 0x7F;

    // For JAL, no conditions, just jump
    if (opcode == 0x6F) {
        int32_t imm20 = (instr >> 31) & 0x1;
        int32_t imm10_1 = (instr >> 21) & 0x3FF;
        int32_t imm11 = (instr >> 20) & 0x1;
        int32_t imm19_12 = (instr >> 12) & 0xFF;
        int32_t offset = (imm20 << 20) | (imm19_12 << 12) | (imm11 << 11) | (imm10_1 << 1);
        // Sign extension
        if (offset & 0x100000) offset |= 0xFFE00000;
        predicted_pc = current_pc + offset;
    }

    next_if_id_reg.pc = current_pc;
    next_if_id_reg.instruction = instr;
    next_if_id_reg.valid = true;
    program_counter_ = predicted_pc;
}

// static prediction in execution stage
void RVSSVM::UpdatePredictorStatic() {
    //this execution stage is for getting the branch flag and next pc
    ExecuteStage();
    flush_signal_ = false;
    
    if(id_ex_reg.valid == false) return; 

    // If branch taken
    if (branch_flag_) {
        // JAL already predicted no flush.
        if (id_ex_reg.opcode == 0x6F) {
            return; 
        }
        
        // Conditional branch
        flush_signal_ = true;
        program_counter_ = next_pc_; 
        total_flushes_++;
    }
}

// Handles both static and dynamic modes
void RVSSVM::RunBranchPrediction() {
    // resetting the BHT array
    for (int i = 0; i < RVSSVM::BHT_SIZE; ++i) {
    BHT[i] = 0;
    }

    // reset pipeline state
    if_id_reg.valid = false; next_if_id_reg.valid = false;
    id_ex_reg.valid = false; next_id_ex_reg.valid = false;
    ex_mem_reg.valid = false; next_ex_mem_reg.valid = false;
    mem_wb_reg.valid = false; next_mem_wb_reg.valid = false;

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

    while (!stop_requested_ && (program_counter_ < program_size_ || if_id_reg.valid || id_ex_reg.valid || ex_mem_reg.valid || mem_wb_reg.valid)) {
        
        // use forwarding logic for data hazards
        CheckLoadUseHazard(); 
        WriteBackStage();
        MemoryStage();
        SolveForwarding();
        
        // static prediction check
        if (use_dynamic_predictor)
            UpdatePredictorDynamic();
        else
            UpdatePredictorStatic();

        // If flush is present.
        if (flush_signal_) {
            next_id_ex_reg.valid = false; 
            next_if_id_reg.valid = false;
            // PC updated in UpdatePredictorStatic
            stall_signal_ = false;
        } 
        // Stall is present.
        else if (stall_signal_) {
            next_id_ex_reg.valid = false; // Nop bubble
            next_id_ex_reg.reg_write = false; next_id_ex_reg.mem_write = false;
            next_id_ex_reg.mem_read = false; next_id_ex_reg.branch = false;
            total_stalls_++;
        } else {
            DecodeStage();
        }

        if (stall_signal_) {
             next_if_id_reg = if_id_reg; // Freeze Fetch
        } 
        else {
             if (use_dynamic_predictor)
                PredictFetchDynamic();
            else
                PredictFetchStatic(); 
        }

        mem_wb_reg = next_mem_wb_reg;
        ex_mem_reg = next_ex_mem_reg;
        id_ex_reg  = next_id_ex_reg;
        if_id_reg  = next_if_id_reg;

        cycle_s_++;
    }

    std::cout << "BranchPrediction Finished." << std::endl;
    PrintStats();
} 
      



