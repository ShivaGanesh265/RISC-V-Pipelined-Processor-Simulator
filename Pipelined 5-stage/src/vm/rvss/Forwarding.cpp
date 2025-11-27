#include "vm/rvss/rvss_vm.h"
#include <iostream>
#include <iomanip>

void RVSSVM::CheckLoadUseHazard() {
    stall_signal_ = false;

    // Check if instruction currently in EX is a load instruction
    bool is_load = id_ex_reg.valid && id_ex_reg.mem_read;

    if (is_load) {
        uint8_t ex_rd = id_ex_reg.rd;
        // Take from if/id reg
        uint8_t id_rs1 = (if_id_reg.instruction >> 15) & 0x1F;
        uint8_t id_rs2 = (if_id_reg.instruction >> 20) & 0x1F;

        // stall for load result.
        if (ex_rd != 0 && (ex_rd == id_rs1 || ex_rd == id_rs2)) {
            stall_signal_ = true; 
        }
    }
}

void RVSSVM::SolveForwarding() {
    if (!id_ex_reg.valid) return;

    uint8_t rs1 = id_ex_reg.rs1;
    uint8_t rs2 = id_ex_reg.rs2;
    uint8_t rs1_type = id_ex_reg.rs1_type;
    uint8_t rs2_type = id_ex_reg.rs2_type;

    // Ex hazard
    if (ex_mem_reg.valid && ex_mem_reg.reg_write && ex_mem_reg.rd != 0) {
        // Forward to input 1
        if (ex_mem_reg.rd == rs1 && ex_mem_reg.dest_reg_type == rs1_type) {
            id_ex_reg.read_data1 = ex_mem_reg.alu_result;
        }
        
        // forward to input 2
        if (ex_mem_reg.rd == rs2 && ex_mem_reg.dest_reg_type == rs2_type) {
            id_ex_reg.read_data2 = ex_mem_reg.alu_result;
        }
    }

    // forward from writeback
    if (mem_wb_reg.valid && mem_wb_reg.reg_write && mem_wb_reg.rd != 0) {
        
        uint64_t wb_data = (mem_wb_reg.mem_read) ? mem_wb_reg.memory_data : mem_wb_reg.alu_result;

        if (mem_wb_reg.rd == rs1 && mem_wb_reg.dest_reg_type == rs1_type) {
            // forward if mem didnt have the data
            bool mem_handled = (ex_mem_reg.valid && ex_mem_reg.reg_write && 
                                ex_mem_reg.rd == rs1 && ex_mem_reg.dest_reg_type == rs1_type);
            
            if (!mem_handled) {
                id_ex_reg.read_data1 = wb_data;
            }
        }

        // forward to source 2
        if (mem_wb_reg.rd == rs2 && mem_wb_reg.dest_reg_type == rs2_type) {
            bool mem_handled = (ex_mem_reg.valid && ex_mem_reg.reg_write && 
                                ex_mem_reg.rd == rs2 && ex_mem_reg.dest_reg_type == rs2_type);
            
            if (!mem_handled) {
                id_ex_reg.read_data2 = wb_data;
            }
        }
    }
}

void RVSSVM::RunForwarding() {
    // reset state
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

    instructions_retired_ = 0; cycle_s_ = 0; total_stalls_ = 0; total_flushes_ = 0; program_counter_ = 0;

    std::cout << "ForwardingMode" << std::endl;

    while (!stop_requested_ && (program_counter_ < program_size_ || if_id_reg.valid || id_ex_reg.valid || ex_mem_reg.valid || mem_wb_reg.valid)) {
        
        // Check load hazard 
        CheckLoadUseHazard();

        // run the stages
        WriteBackStage(); 
        MemoryStage();    

        // apply forwarding before execute stage takes the data
        SolveForwarding(); 
        
        ExecuteStage();   

        // control hazards
        flush_signal_ = (id_ex_reg.valid && id_ex_reg.branch && branch_flag_);

        if (flush_signal_) stall_signal_ = false;

        if (flush_signal_) {
             next_id_ex_reg.valid = false; // Flush Decode
        }
        else if (stall_signal_) {
            // Insert bubble : nop
            next_id_ex_reg.valid = false;
            next_id_ex_reg.reg_write = false; next_id_ex_reg.mem_write = false;
            next_id_ex_reg.mem_read = false; next_id_ex_reg.branch = false;
            
            total_stalls_++;
        } 
        else {
            DecodeStage();
        }

        // Handle fetch stage
        if (flush_signal_) {
             next_if_id_reg.valid = false; // Flush Fetch
             program_counter_ = next_pc_;  // Update PC
             total_flushes_++;
        }
        else if (stall_signal_) {
             next_if_id_reg = if_id_reg; // freezing
        } 
        else {
            FetchStage();
        }

        // 7. Clock Update
        mem_wb_reg = next_mem_wb_reg;
        ex_mem_reg = next_ex_mem_reg;
        id_ex_reg  = next_id_ex_reg;
        if_id_reg  = next_if_id_reg;

        cycle_s_++;
    }

    std::cout << "ForwardingMode Finished." << std::endl;
    PrintStats(); 
}