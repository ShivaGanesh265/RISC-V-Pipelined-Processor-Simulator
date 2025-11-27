#include "vm/rvss/rvss_vm.h"
#include <iostream>
#include <cstring>
#include <iomanip>
#include "globals.h"
#include "utils.h"

void RVSSVM::RunPipeline() {
    // reset pipeline registers and their state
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
    branch_flag_ = false; // Resetting the branch state
    next_pc_ = 0;

    // We are resetting the statistics which we display after we ran each mode.
    instructions_retired_ = 0;
    cycle_s_ = 0;
    total_stalls_ = 0;
    total_flushes_ = 0;
    program_counter_ = 0; 

    std::cout << "[Pipeline]" << std::endl;

    while (!stop_requested_ && (program_counter_ < program_size_ || if_id_reg.valid || id_ex_reg.valid || ex_mem_reg.valid || mem_wb_reg.valid)) {
        
        // Execute stages in reverse order, this will simulate pipeline behaviour.
        WriteBackStage(); 
        MemoryStage();  
        ExecuteStage();

        //This is for control flow changes from Execute stage
        if (id_ex_reg.valid && id_ex_reg.branch && branch_flag_) {
             program_counter_ = next_pc_;
             next_if_id_reg.valid = false; 
        }
        DecodeStage();

        // Fetch new instruction only if the branch is not taken(Like in the control hazards)
        if (!(id_ex_reg.valid && id_ex_reg.branch && branch_flag_)) {
             FetchStage();     
        }

        // We are moving them to the next stage(Like a pipeline)
        mem_wb_reg = next_mem_wb_reg;
        ex_mem_reg = next_ex_mem_reg;
        id_ex_reg  = next_id_ex_reg;
        if_id_reg  = next_if_id_reg;

        cycle_s_++;
    }

    std::cout << "[Pipeline]Finished or Stopped." << std::endl;
    PrintStats();
}

void RVSSVM::FetchStage() {
    // Stop fetching if we are past the program end
    if (program_counter_ >= program_size_) {
        next_if_id_reg.valid = false;
        next_if_id_reg.instruction = 0; // Injecting Nop here.
        return;
    }

    uint32_t instr = memory_controller_.ReadWord(program_counter_);

    // Updating next pipeline register.
    next_if_id_reg.pc = program_counter_;
    next_if_id_reg.instruction = instr;
    next_if_id_reg.valid = true;

    program_counter_ += 4;
}

void RVSSVM::DecodeStage() {
    if (!if_id_reg.valid) {
        next_id_ex_reg.valid = false;
        return;
    }

    uint32_t instr = if_id_reg.instruction;
    uint64_t pc = if_id_reg.pc;

    control_unit_.SetControlSignals(instr);

    // Setting control signals in ID/EX register
    next_id_ex_reg.reg_write = control_unit_.GetRegWrite();
    next_id_ex_reg.mem_read  = control_unit_.GetMemRead();
    next_id_ex_reg.mem_write = control_unit_.GetMemWrite();
    next_id_ex_reg.branch    = control_unit_.GetBranch();
    next_id_ex_reg.alu_src   = control_unit_.GetAluSrc();
    
    // From the instruction get all the values of the fields.
    next_id_ex_reg.opcode = instr & 0x7F;
    next_id_ex_reg.rd     = (instr >> 7) & 0x1F;
    next_id_ex_reg.funct3 = (instr >> 12) & 0x7;
    next_id_ex_reg.rs1    = (instr >> 15) & 0x1F;
    next_id_ex_reg.rs2    = (instr >> 20) & 0x1F;
    next_id_ex_reg.funct7 = (instr >> 25) & 0x7F;

    //this is for register type, like 1 for Gpr and 2 for Fpr
    uint8_t rs1_type = 1; 
    uint8_t rs2_type = 1;
    uint8_t dest_type = 1;

    uint8_t opcode = next_id_ex_reg.opcode;
    uint8_t funct7 = next_id_ex_reg.funct7;

    if (instruction_set::isFInstruction(instr) || instruction_set::isDInstruction(instr)) {
        
        // This is for floating point arithmetic
        if (opcode == 0x53) {
            // Making the types to 2(Fpr) 
            rs1_type = 2; 
            rs2_type = 2; 
            dest_type = 2; 

            // Here, conversion i.e int -> float.
            if (funct7 == 0b1101000 || funct7 == 0b1101001 || funct7 == 0b1111000 || funct7 == 0b1111001) {
                rs1_type = 1; // Input is Integer
            }
            
            // Conversions: Float -> int
            else if (funct7 == 0b1100000 || funct7 == 0b1100001 || 
                     funct7 == 0b1010000 || funct7 == 0b1010001 || 
                     funct7 == 0b1110000 || funct7 == 0b1110001) {
                dest_type = 1; // Output is Integer
            }
        }
        // Float load-case.
        else if (opcode == 0x07) {
            rs1_type = 1;
            rs2_type = 0;
            dest_type = 2; 
        }
        // Floating point store case.
        else if (opcode == 0x27) {
            rs1_type = 1; 
            rs2_type = 2; 
            dest_type = 0; 
        }
        else {
            // for all remaining F-instructions 
            rs1_type = 2; rs2_type = 2; dest_type = 2;
        }

    } else {
        // Defualt, Integer registers
        rs1_type = 1;
        rs2_type = 1;
        dest_type = 1;
    }

    // reading the register files based on the type.
    if (rs1_type == 2) next_id_ex_reg.read_data1 = registers_.ReadFpr(next_id_ex_reg.rs1);
    else               next_id_ex_reg.read_data1 = registers_.ReadGpr(next_id_ex_reg.rs1);

    if (rs2_type == 2) next_id_ex_reg.read_data2 = registers_.ReadFpr(next_id_ex_reg.rs2);
    else               next_id_ex_reg.read_data2 = registers_.ReadGpr(next_id_ex_reg.rs2);

    next_id_ex_reg.dest_reg_type = dest_type;
    next_id_ex_reg.rs1_type = rs1_type;
    next_id_ex_reg.rs2_type = rs2_type;

    // Immediate generation
    next_id_ex_reg.immediate = ImmGenerator(instr);

    // Passing PC
    next_id_ex_reg.pc = pc;
    next_id_ex_reg.valid = true;
    next_id_ex_reg.predicted_taken = if_id_reg.predicted_taken;
}

void RVSSVM::ExecuteStage() {
    if (!id_ex_reg.valid) {
        next_ex_mem_reg.valid = false;
        return;
    }
    if (id_ex_reg.opcode == 0b1110011 && id_ex_reg.funct3 == 0b000) {
        HandleSyscall();
        
        // Added Syscall exit, if needed
        if (stop_requested_) {
            next_if_id_reg.valid = false; // Flush Fetch
            next_id_ex_reg.valid = false; // Flush Decode
            return;
        }
    }

    uint64_t input1 = id_ex_reg.read_data1;
    
    // input 2 is either read data or an immediate value.
    uint64_t input2 = (id_ex_reg.alu_src) ? static_cast<uint64_t>(id_ex_reg.immediate) : id_ex_reg.read_data2;
    
    // Temp instruction made for the GetAluSignal function.
    uint32_t temp_instr = (id_ex_reg.funct7 << 25) | (id_ex_reg.rs2 << 20) | (id_ex_reg.rs1 << 15) | (id_ex_reg.funct3 << 12) | (id_ex_reg.rd << 7) | id_ex_reg.opcode;
    
    // Note: We need the ALU Op from the control unit logic.
    alu::AluOp operation = control_unit_.GetAluSignal(temp_instr, control_unit_.GetAluOp());

    bool overflow = false;
    uint64_t result = 0;
    uint8_t fcsr_flags = 0;

    // This is here to correct LUI logic
    if (id_ex_reg.opcode == 0b0110111) { 
         // Result = Imm << 12
         result = static_cast<uint64_t>(id_ex_reg.immediate) << 12;
    }
    else if (id_ex_reg.opcode == 0b0010111) { 
         // Result = PC + (Imm << 12)
         result = id_ex_reg.pc + (static_cast<uint64_t>(id_ex_reg.immediate) << 12);
    }

    // Executing ALU operation
    else if (instruction_set::isFInstruction(temp_instr) || instruction_set::isDInstruction(temp_instr)) { 
        uint64_t rs3_val = 0; 
        // This is Fp alu operation
        std::tie(result, fcsr_flags) = alu::Alu::fpexecute(operation, input1, input2, rs3_val, id_ex_reg.funct3);
    } 
    else {
        // Integer Operation
        std::tie(result, overflow) = alu_.execute(operation, input1, input2);
    }

    branch_flag_ = false; 
    next_pc_ = 0;

    if (id_ex_reg.branch) {
        switch (id_ex_reg.funct3) {
            case 0b000: branch_flag_ = (result == 0); break; // BEQ 
            case 0b001: branch_flag_ = (result != 0); break; // BNE
            case 0b100: branch_flag_ = (result == 1); break; // BLT
            case 0b101: branch_flag_ = (result == 0); break; // BGE
            case 0b110: branch_flag_ = (result == 1); break; // BLTU
            case 0b111: branch_flag_ = (result == 0); break; // BGEU
        }
        if (branch_flag_) {
             next_pc_ = id_ex_reg.pc + id_ex_reg.immediate;
        }
    }

    // for JAL.
    if (id_ex_reg.opcode == 0b1101111) { 
         branch_flag_ = true; 
         next_pc_ = id_ex_reg.pc + id_ex_reg.immediate;
         result = id_ex_reg.pc + 4;
    }
    else if (id_ex_reg.opcode == 0b1100111) { // JALR
         branch_flag_ = true;
         next_pc_ = (input1 + id_ex_reg.immediate) & ~1;
         result = id_ex_reg.pc + 4;
    }

    // Passing the data
    next_ex_mem_reg.alu_result = result;
    next_ex_mem_reg.write_data = id_ex_reg.read_data2;
    next_ex_mem_reg.rd         = id_ex_reg.rd;
    next_ex_mem_reg.funct3     = id_ex_reg.funct3;
    next_ex_mem_reg.reg_write = id_ex_reg.reg_write;
    next_ex_mem_reg.mem_read  = id_ex_reg.mem_read;
    next_ex_mem_reg.mem_write = id_ex_reg.mem_write;
    next_ex_mem_reg.pc        = id_ex_reg.pc;
    next_ex_mem_reg.dest_reg_type = id_ex_reg.dest_reg_type;
    next_ex_mem_reg.valid     = true;
}

void RVSSVM::MemoryStage() {
    if (!ex_mem_reg.valid) {
        next_mem_wb_reg.valid = false;
        return;
    }

    uint64_t addr = ex_mem_reg.alu_result;
    uint64_t mem_data = 0;

    // Memory reading
    if (ex_mem_reg.mem_read) {
        switch (ex_mem_reg.funct3) {
            case 0b000: // LB (8-bit)
                mem_data = (int8_t)CacheRead(addr, 1); 
                break;
            case 0b001: // LH (16-bit)
                mem_data = (int16_t)CacheRead(addr, 2); 
                break;
            case 0b010: // LW (32-bit)
                mem_data = (int32_t)CacheRead(addr, 4); 
                break;
            case 0b011: // LD (64-bit)
                mem_data = CacheRead(addr, 8); 
                break;
            case 0b100: // LBU (Unsigned 8-bit)
                mem_data = (uint8_t)CacheRead(addr, 1); 
                break;
            case 0b101: // LHU (Unsigned 16-bit)
                mem_data = (uint16_t)CacheRead(addr, 2); 
                break;
            case 0b110: // LWU (Unsigned 32-bit)
                mem_data = (uint32_t)CacheRead(addr, 4); 
                break;
            default:    
                mem_data = CacheRead(addr, 4); 
                break;
        }
    }

    // Memory writing
    if (ex_mem_reg.mem_write) {
        uint64_t val = ex_mem_reg.write_data;
        switch (ex_mem_reg.funct3) {
            case 0b000: // SB
                CacheWrite(addr, val, 1);
                break;
            case 0b001: // SH
                CacheWrite(addr, val, 2);
                break;
            case 0b010: // SW
                CacheWrite(addr, val, 4);
                break;
            case 0b011: // SD
                CacheWrite(addr, val, 8);
                break;
            default:    
                CacheWrite(addr, val, 4);
                break;
        }
    }

    // Passing data to WB
    next_mem_wb_reg.memory_data = mem_data;
    next_mem_wb_reg.alu_result  = ex_mem_reg.alu_result;
    next_mem_wb_reg.rd          = ex_mem_reg.rd;
    next_mem_wb_reg.reg_write   = ex_mem_reg.reg_write;
    next_mem_wb_reg.mem_read    = ex_mem_reg.mem_read; 
    next_mem_wb_reg.pc          = ex_mem_reg.pc;
    next_mem_wb_reg.dest_reg_type = ex_mem_reg.dest_reg_type;
    next_mem_wb_reg.valid       = true;
}

void RVSSVM::WriteBackStage() {
    if (!mem_wb_reg.valid) {
        return;
    }

    // This is for slecting the write data from memory or ALU result
    uint64_t write_data = (mem_wb_reg.mem_read) ? mem_wb_reg.memory_data : mem_wb_reg.alu_result;

    // Write back to register
    if (mem_wb_reg.reg_write) {
        
        // write to Fpr
        if (mem_wb_reg.dest_reg_type == 2) {
             registers_.WriteFpr(mem_wb_reg.rd, write_data);
        } 
        // write to Gpr
        else if (mem_wb_reg.dest_reg_type == 1 && mem_wb_reg.rd != 0) {
             registers_.WriteGpr(mem_wb_reg.rd, write_data);
        }
    }

    // Numbner of instructions completed.
    instructions_retired_++;
}

void RVSSVM::PrintStats() {
    double cpi = (instructions_retired_ > 0) ? (double)cycle_s_ / instructions_retired_ : 0.0;
    double ipc = (cycle_s_ > 0) ? (double)instructions_retired_ / cycle_s_ : 0.0;
    double stall_rate = (cycle_s_ > 0) ? ((double)total_stalls_ / cycle_s_) * 100.0 : 0.0;
    double flush_rate = (cycle_s_ > 0) ? ((double)total_flushes_ / cycle_s_) * 100.0 : 0.0;

    std::cout << "\nSimulation Statistics: \n";
    std::cout << "Total Cycles:       " << cycle_s_ << "\n";
    std::cout << "Instructions:       " << instructions_retired_ << "\n";
    std::cout << "Stalls:             " << total_stalls_ << "\n";
    std::cout << "Flushes:            " << total_flushes_ << "\n";

    if (total_branches_ > 0) {
        double accuracy = 100.0 * (1.0 - ((double)total_branch_misses_ / total_branches_));
        std::cout << "Branch Prediction:  " << std::fixed << std::setprecision(2) << accuracy << "% Accuracy";
        std::cout << " (" << (total_branches_ - total_branch_misses_) << " / " << total_branches_ << ")\n";
    }
    
    std::cout << std::fixed << std::setprecision(4);
    std::cout << "CPI:                " << cpi << "\n";
    std::cout << "IPC:                " << ipc << "\n";
    std::cout << "Pipeline Efficiency:" << (ipc * 100.0) << "%\n";
    std::cout << "Stall rate:     " << stall_rate << "% of cycles\n";
    std::cout << "Flush rate:     " << flush_rate << "% of cycles\n";
    std::cout << "\n";
    if(data_cache_) {
        data_cache_->PrintStats(); // <--- This prints Hits/Misses
    }
    std::cout << "\n";
}
