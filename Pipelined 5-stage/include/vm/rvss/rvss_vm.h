/**
 * @file rvss_vm.h
 * @brief RVSS VM definition
 * @author Vishank Singh, https://github.com/VishankSingh
 */
#ifndef RVSS_VM_H
#define RVSS_VM_H


#include "vm/vm_base.h"
#include "vm/cache/cache.h"

#include "rvss_control_unit.h"

#include <stack>
#include <vector>
#include <iostream>
#include <cstdint>
#include "common/instructions.h"

// TODO: use a circular buffer instead of a stack for undo/redo

struct RegisterChange {
  unsigned int reg_index;
  unsigned int reg_type; // 0 for GPR, 1 for CSR, 2 for FPR
  uint64_t old_value;
  uint64_t new_value;
};

struct MemoryChange {
  uint64_t address;
  std::vector<uint8_t> old_bytes_vec; 
  std::vector<uint8_t> new_bytes_vec; 
};

struct StepDelta {
  uint64_t old_pc;
  uint64_t new_pc;
  std::vector<RegisterChange> register_changes;
  std::vector<MemoryChange> memory_changes;
};


// class RingUndoRedo {
//   std::vector<StepDelta> buffer_;
//   int current_;      // index of current state
//   int size_;         // number of valid entries
//   int head_;
//   const int capacity_;

//  public:
//   explicit RingUndoRedo(int cap)
//     : buffer_(cap), current_(-1), size_(0), head_(-1), capacity_(cap) {}

//   void push(const StepDelta& delta) {
//     head_ = (head_ + 1) % capacity_;
//     buffer_[head_] = delta;
//     current_ = head_;  // move current to new step

//     if (size_ < capacity_)
//         size_++;
//     else {
//         ; // overwrite oldest entry
//     }

//     // Invalidate all redos beyond head_
//     int i = (head_ + 1) % capacity_;
//     while (i != current_) {
//         buffer_[i] = StepDelta(); // or mark invalid
//         i = (i + 1) % capacity_;
//     }
// }


//   bool can_undo() const {
//     return size_ > 0 && current_ != -1;
//   }

//   bool can_redo() const {
//     return current_ != head_ && !buffer_[(current_ + 1) % capacity_].register_changes.empty();
// }

//   StepDelta undo() {
//     if (!can_undo()) throw std::runtime_error("Nothing to undo");
//     StepDelta delta = buffer_[current_];
//     current_ = (current_ - 1 + capacity_) % capacity_;
//     return delta;
//   }

//   StepDelta redo() {
//     if (!can_redo()) throw std::runtime_error("Nothing to redo");

//     current_ = (current_ + 1) % capacity_;
//     return buffer_[current_];
// }
// };


struct IF_ID_Register {
    uint64_t pc = 0;
    uint32_t instruction = 0x00000013; // Default to NOP (addi x0, x0, 0)
    bool valid = false;             // Helps with flushing/stalling later
    bool predicted_taken = false;
};

struct ID_EX_Register {
    uint64_t pc = 0;
    
    // Control Signals 
    bool reg_write = false;
    bool mem_read = false;
    bool mem_write = false;
    bool branch = false;
    bool alu_src = false; // 0 = reg, 1 = imm
    
    // Data like read data and imm
    uint64_t read_data1 = 0;
    uint64_t read_data2 = 0;
    int64_t  immediate = 0;
    
    // Register indexes
    uint8_t  rs1 = 0;
    uint8_t  rs2 = 0;
    uint8_t  rd = 0; 
    
    // fields decoded from instruction.
    uint8_t  opcode = 0;
    uint8_t  funct3 = 0;
    uint8_t  funct7 = 0;

    // register types
    uint8_t dest_reg_type = 1; 
    uint8_t rs1_type = 1;
    uint8_t rs2_type = 1;
    
    bool valid = false;
    bool predicted_taken = false;
};

struct EX_MEM_Register {
    uint64_t pc = 0; 

    // Control Signals
    bool reg_write = false;
    bool mem_read = false;
    bool mem_write = false;
    
    // Data initialization
    uint64_t alu_result = 0;
    uint64_t write_data = 0;
    uint8_t  rd = 0;
    uint8_t  funct3 = 0;      

    uint8_t dest_reg_type = 1;
    
    bool valid = false;
};

struct MEM_WB_Register {
    uint64_t pc = 0;

    // Control Signals
    bool reg_write = false;
    bool mem_read = false; // To distinguish between write back ALU result or Memory result

    // Data initialization
    uint64_t memory_data = 0; // Data read from memory
    uint64_t alu_result = 0;  // Data passed through from ALU
    uint8_t  rd = 0;

    uint8_t dest_reg_type = 1;
    
    bool valid = false;
};



class RVSSVM : public VmBase {
 public:
  RVSSControlUnit control_unit_;
  std::atomic<bool> stop_requested_ = false;


  std::stack<StepDelta> undo_stack_;
  std::stack<StepDelta> redo_stack_;
  // RingUndoRedo history_{1000}; // or however many steps you want to store

  StepDelta current_delta_;

  // intermediate variables
  int64_t execution_result_{};
  int64_t memory_result_{};
  // int64_t memory_address_{};
  // int64_t memory_data_{};
  uint64_t return_address_{};

  bool branch_flag_ = false;
  int64_t next_pc_{}; // for jal, jalr,

  // CSR intermediate variables
  uint16_t csr_target_address_{};
  uint64_t csr_old_value_{};
  uint64_t csr_write_val_{};
  uint8_t csr_uimm_{};

  void Fetch();

  void Decode();

  void Execute();
  void ExecuteFloat();
  void ExecuteDouble();
  void ExecuteCsr();
  void HandleSyscall();

  void WriteMemory();
  void WriteMemoryFloat();
  void WriteMemoryDouble();

  void WriteBack();
  void WriteBackFloat();
  void WriteBackDouble();
  void WriteBackCsr();

  // Pipeline registers
  IF_ID_Register  if_id_reg;
  ID_EX_Register  id_ex_reg;
  EX_MEM_Register ex_mem_reg;
  MEM_WB_Register mem_wb_reg;

  // Pipeline registers (xext state)
  IF_ID_Register  next_if_id_reg;
  ID_EX_Register  next_id_ex_reg;
  EX_MEM_Register next_ex_mem_reg;
  MEM_WB_Register next_mem_wb_reg;

  uint64_t total_stalls_ = 0;   
  uint64_t total_flushes_ = 0;
  uint64_t total_branches_ = 0;
  uint64_t total_branch_misses_ = 0;
  static const int BHT_SIZE = 64;
  uint8_t BHT[BHT_SIZE] = {};
  bool enable_forwarding_ = false;       // If false, we use Stalling (Mode 2 logic)
  bool enable_branch_prediction_ = false; // If true, we use BHT/Static logic
  bool use_dynamic_predictor_ = false;
  


  bool use_dynamic_predictor = false; 


  // Set to true when we need to freeze PC/IF/ID
  bool stall_signal_ = false;  
  bool flush_signal_ = false;


  // new function to run these modes independently of each other.
  void RunConfigurable();

  void CheckHazard();
  void CheckLoadUseHazard();  
  void SolveForwarding();
  
  void PrintStats();

  // Pipeline Main Loop
  void RunPipeline(); 
  void RunStall();       // StallOnly.cpp
  void RunForwarding();// Forwarding.cpp
  void RunBranchPrediction();
  void PredictFetchStatic(); 
  void UpdatePredictorStatic();
  void PredictFetchDynamic();   
  void UpdatePredictorDynamic();

  // Pipeline Stages
  void FetchStage();  
  void DecodeStage();
  void ExecuteStage();
  void MemoryStage();
  void WriteBackStage();
  void ConfigureDataCache(int policy_id, int associativity);

  cache::Cache* data_cache_ = nullptr;
  uint64_t CacheRead(uint64_t addr, int bytes);
  void CacheWrite(uint64_t addr, uint64_t value, int bytes);

  RVSSVM();
  ~RVSSVM();

  void Run() override;
  void DebugRun() override;
  void Step() override;
  void Undo() override;
  void Redo() override;
  void Reset() override;

  void RequestStop() {
    stop_requested_ = true;
  }

  bool IsStopRequested() const {
    return stop_requested_;
  }
  
  void ClearStop() {
    stop_requested_ = false;
  }

  void PrintType() {
    std::cout << "rvssvm" << std::endl;
  }
};

#endif // RVSS_VM_H
