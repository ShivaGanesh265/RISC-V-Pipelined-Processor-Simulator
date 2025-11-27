/**
 * @file cache.h
 * @brief File containing the cache class for the virtual machine
 * @author Vishank Singh, https://github.com/VishankSingh
 */
#ifndef CACHE_H
#define CACHE_H

#include <cstdint>
#include <vector>
#include <random>

class MemoryController;

namespace cache {

enum class ReplacementPolicy {
  LRU,    ///< Least Recently Used
  FIFO,   ///< First In First Out
  Random  ///< Random replacement
};

enum class CacheType {
  Instruction, ///< Cache for instructions
  Data         ///< Cache for data
};

enum class CacheLineState {
  Valid,       ///< Cache line is valid
  Invalid,     ///< Cache line is invalid
  Dirty        ///< Cache line has been modified
};

enum class WriteHitPolicy {
  WriteThrough, ///< Write through policy
  WriteBack     ///< Write back policy
};

enum class WriteMissPolicy {
  NoWriteAllocate, ///< Do not allocate on write miss
  WriteAllocate    ///< Allocate on write miss
};

struct CacheConfig {
  unsigned long lines = 64;  ///< Number of lines in the cache
  unsigned long associativity = 4; ///< Associativity of the cache
  unsigned long words_per_line = 4; ///< Number of words per line in the cache
  ReplacementPolicy replacement_policy = ReplacementPolicy::LRU; ///< Replacement policy for the cache
  CacheType cache_type = CacheType::Data; ///< Type of cache (instruction or data)
  WriteHitPolicy write_hit_policy = WriteHitPolicy::WriteBack; ///< Write hit policy
  WriteMissPolicy write_miss_policy = WriteMissPolicy::NoWriteAllocate; ///< Write miss policy
  unsigned long size = 0;   ///< Size of the cache in bytes
};

struct CacheLine {
  CacheLineState state = CacheLineState::Invalid; ///< State of the cache line
  unsigned long tag = 0;    ///< Tag for the cache line
  std::vector<uint8_t> data; ///< Data stored in the cache line

  unsigned long timestamp = 0;
  
};

struct CacheStats {
  unsigned long accesses = 0; ///< Total number of accesses to the cache
  unsigned long hits = 0;     ///< Total number of hits in the cache
  unsigned long misses = 0;   ///< Total number of misses in the cache


};

struct CacheSet {
  unsigned long associativity; ///< Associativity of the cache set
  std::vector<CacheLine> lines; ///< Lines in the cache set

  CacheSet(unsigned long assoc)
    : associativity(assoc), lines(assoc) {}
};

class Cache {
  public:
  bool enabled = true; ///< Flag to indicate if the cache is enabled
  CacheType type; ///< Type of cache (instruction or data)
  CacheConfig config; ///< Configuration of the cache
  CacheStats stats; ///< Statistics for the cache

  std::vector<CacheSet> sets;
  MemoryController* mem_controller = nullptr;

  unsigned long global_counter = 0;
  Cache(CacheConfig cfg, MemoryController* mem_ptr);

  uint8_t ReadByte(uint64_t address);
  void WriteByte(uint64_t address, uint8_t value);

  CacheLine* get_victim_line(CacheSet& set);

  void Flush();
  void PrintStats();
  private:
  void get_address_components(uint64_t address, uint64_t& tag, uint64_t& index, uint64_t& offset);

};



} // namespace cache



#endif // CACHE_H