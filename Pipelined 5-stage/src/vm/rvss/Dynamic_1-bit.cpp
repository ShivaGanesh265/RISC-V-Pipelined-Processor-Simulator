#include "vm/rvss/rvss_vm.h"
#include "utils.h"
#include "globals.h"
#include <iostream>
#include <iomanip>

// Uses 1-bit BHT.
void RVSSVM::PredictFetchDynamic() {
    if (program_counter_ >= program_size_) {
        next_if_id_reg.valid = false;
        next_if_id_reg.instruction = 0; // put nop
        next_if_id_reg.predicted_taken = false;
        return;
    }

    uint32_t instr = memory_controller_.ReadWord(program_counter_);
    uint64_t current_pc = program_counter_; 
    
    // Not taken, default.
    uint64_t predicted_pc = current_pc + 4; 
    bool predicted_taken = false;

    uint8_t opcode = instr & 0x7F;
    
    // Check the BHT history for conditional branches like beq and all.
    if (opcode == 0x63) {
        int32_t imm12 = (instr >> 31) & 0x1;
        int32_t imm10_5 = (instr >> 25) & 0x3F;
        int32_t imm4_1 = (instr >> 8) & 0xF;
        int32_t imm11 = (instr >> 7) & 0x1;
        int32_t offset = (imm12 << 12) | (imm11 << 11) | (imm10_5 << 5) | (imm4_1 << 1);
        if (offset & 0x1000) offset |= 0xFFFFE000;

        int index = (current_pc >> 2) & (RVSSVM::BHT_SIZE - 1);
        uint8_t prediction_bit = BHT[index]; 

        // If BHT table history says taken, jump.
        if (prediction_bit == 1) {
             predicted_pc = current_pc + offset; 
             predicted_taken = true;
        }
    }
    // always jumps like JAL, predict taken always.
    else if (opcode == 0x6F) { 
        int32_t imm20 = (instr >> 31) & 0x1;
        int32_t imm10_1 = (instr >> 21) & 0x3FF;
        int32_t imm11 = (instr >> 20) & 0x1;
        int32_t imm19_12 = (instr >> 12) & 0xFF;
        int32_t offset = (imm20 << 20) | (imm19_12 << 12) | (imm11 << 11) | (imm10_1 << 1);
        if (offset & 0x100000) offset |= 0xFFE00000;
        
        predicted_pc = current_pc + offset;
        predicted_taken = true;
    }

    // Update the next pipeline register
    next_if_id_reg.pc = current_pc; 
    next_if_id_reg.instruction = instr;
    next_if_id_reg.valid = true;
    // pass the prediction forward.
    next_if_id_reg.predicted_taken = predicted_taken;

    program_counter_ = predicted_pc;
}   



void RVSSVM::UpdatePredictorDynamic() {
    // Run EX stage to resolve branch outcome for the instruction in ID/EX
    ExecuteStage();

    flush_signal_ = false;
    if (!id_ex_reg.valid) return;

    uint8_t opcode = id_ex_reg.opcode;

    // conditional branch like beq and all.
    if (opcode == 0x63) {
        total_branches_++;

        // compute index of the BHT table using the branch's static PC 
        uint64_t branch_pc = id_ex_reg.pc;
        int index = (branch_pc >> 2) & (RVSSVM::BHT_SIZE - 1); 

        bool actual_taken = branch_flag_;
        bool predicted_taken = id_ex_reg.predicted_taken; 

        // Update 1-bit BHT entry
        BHT[index] = actual_taken ? 1 : 0;

        // If misprediction then flush.
        if (predicted_taken != actual_taken) {
            total_branch_misses_++;
            
            flush_signal_ = true;
            if (actual_taken) {
                // We should have taken it. Go to the calculated Target.
                program_counter_ = next_pc_; 
            } else {
                // We should NOT have taken it. Go to the next instruction.
                program_counter_ = id_ex_reg.pc + 4;
            }
            total_flushes_++;
        }
    }
    // for JAL already handled (no BHT update).
    else if (opcode == 0x6F) { 
        return;
    }
    // For JALR
    else if (opcode == 0x67) {
        flush_signal_ = true;
        program_counter_ = next_pc_; // Target calculated in Execute
        total_flushes_++;
    }
}


