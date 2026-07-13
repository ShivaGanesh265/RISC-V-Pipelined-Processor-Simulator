#include "vm/rvss/rvss_vm.h"
#include <iostream>
#include <iomanip>

void RVSSVM::CheckHazard() {
    stall_signal_ = false;

    // Take registers from IF/ID stage
    uint8_t id_rs1 = (if_id_reg.instruction >> 15) & 0x1F;
    uint8_t id_rs2 = (if_id_reg.instruction >> 20) & 0x1F;

    // Check if the hazard is on EX.
    if (id_ex_reg.valid && id_ex_reg.reg_write && id_ex_reg.rd != 0) {
        if (id_ex_reg.rd == id_rs1 || id_ex_reg.rd == id_rs2) {
            stall_signal_ = true; // Raise the stall flag
            return;
        }
    }

    // Check for MEM hazard.
    if (ex_mem_reg.valid && ex_mem_reg.reg_write && ex_mem_reg.rd != 0) {
        if (ex_mem_reg.rd == id_rs1 || ex_mem_reg.rd == id_rs2) {
            stall_signal_ = true; // Raise the stall
            return;
        }
    }
}

void RVSSVM::RunStall() {
    // Reset pipeline.
    if_id_reg.valid = false;
    id_ex_reg.valid = false;
    ex_mem_reg.valid = false;
    mem_wb_reg.valid = false;
    
    next_if_id_reg.valid = false;
    next_id_ex_reg.valid = false;
    next_ex_mem_reg.valid = false;
    next_mem_wb_reg.valid = false;

    stall_signal_ = false;
    flush_signal_ = false;

    instructions_retired_ = 0;
    cycle_s_ = 0;
    total_stalls_ = 0;
    total_flushes_ = 0;
    program_counter_ = 0;

    std::cout << "StallMode" << std::endl;

    while (!stop_requested_ && (program_counter_ < program_size_ || if_id_reg.valid || id_ex_reg.valid || ex_mem_reg.valid || mem_wb_reg.valid)) {
        
        CheckHazard();

        WriteBackStage(); 
        MemoryStage();    
        ExecuteStage();

        // Determine if pipeline flush is needed for control hazard.
        flush_signal_ = (id_ex_reg.valid && id_ex_reg.branch && branch_flag_);

        if (flush_signal_) {
            stall_signal_ = false; // flush will override stall flag
        }

        if (flush_signal_) {
            next_id_ex_reg.valid = false; 
        }
        else if (stall_signal_) {
            // Insertt nop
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

        if (flush_signal_) {
            // Control Hazard
            next_if_id_reg.valid = false; // flushing
            program_counter_ = next_pc_; // PC update
            total_flushes_++;
        }
        else if (stall_signal_) {
            // Stall or freezing
            next_if_id_reg = if_id_reg;
        }
        else {
            FetchStage();
        }

        mem_wb_reg = next_mem_wb_reg;
        ex_mem_reg = next_ex_mem_reg;
        id_ex_reg  = next_id_ex_reg;
        if_id_reg  = next_if_id_reg;

        cycle_s_++;
    }

    std::cout << "StallMode Finished." << std::endl;
    PrintStats(); 
}