/**
 * @file cache.cpp
 * @brief File containing the implementation of the cache class for the virtual machine
 * @author Vishank Singh, https://github.com/VishankSingh
 */
#include "vm/cache/cache.h"
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include "vm/memory_controller.h"

namespace cache {

Cache::Cache(CacheConfig cfg, MemoryController* mem_ptr) 
    : config(cfg), mem_controller(mem_ptr) {
    
    std::srand(std::time(nullptr));
    config.size = (config.lines) * (config.words_per_line) * 4;
    stats = {0, 0, 0};
    global_counter = 0;

    if (config.associativity == 0) config.associativity = 1;

    unsigned long num_sets = (config.lines) / (config.associativity);

    sets.resize(num_sets, CacheSet(config.associativity));

    for(auto& set : sets) {
        for(auto& line : set.lines) {
            line.data.resize(config.words_per_line * 4, 0);
            line.state = CacheLineState::Invalid;
            line.tag = 0;
            line.timestamp = 0; 
        }
    }
}

void Cache::get_address_components(uint64_t address, uint64_t& tag, uint64_t& index, uint64_t& offset) {
    unsigned long block_size = config.words_per_line * 4;
    unsigned long num_sets = sets.size();

    offset = address % block_size;
    uint64_t address_without_offset = address / block_size;
    index = address_without_offset % num_sets;
    tag = address_without_offset / num_sets;
}

CacheLine* Cache::get_victim_line(CacheSet& set) {
    // Empty lines
    for (auto& line : set.lines) {
        if (line.state == CacheLineState::Invalid) {
            return &line;
        }
    }

    //  Random replacement policy.
    if (config.replacement_policy == ReplacementPolicy::Random) {
        int r = rand() % set.lines.size();
        return &set.lines[r];
    }

    // LRU and FIFO
    // Find the line with the SMALLEST timestamp
    CacheLine* victim = &set.lines[0];
    
    for (size_t i = 1; i < set.lines.size(); ++i) {
        if (set.lines[i].timestamp < victim->timestamp) {
            victim = &set.lines[i];
        }
    }

    return victim;
}

uint8_t Cache::ReadByte(uint64_t address) {
    if (!enabled){ 
        return mem_controller->ReadByte(address);
    }

    stats.accesses++;
    global_counter++; 

    uint64_t tag, index, offset;
    get_address_components(address,tag,index,offset);
    CacheSet& set = sets[index];

    // Searching for a hit
    for (auto& line : set.lines) {
        if (line.state != CacheLineState::Invalid && line.tag == tag) {
            stats.hits++;
            if (config.replacement_policy == ReplacementPolicy::LRU) {
                line.timestamp = global_counter;
            }
            return line.data[offset];
        }
    }

    // Not hit, then miss
    stats.misses++;
    CacheLine* victim = get_victim_line(set);

    uint64_t block_start = address - offset;
    for (size_t i = 0; i < victim->data.size(); ++i) {
        victim->data[i] = mem_controller->ReadByte(block_start + i);
    }

    victim->state = CacheLineState::Valid;
    victim->tag = tag;
    victim->timestamp = global_counter; 

    return victim->data[offset];
}

void Cache::WriteByte(uint64_t address, uint8_t value) {
    if (!enabled) {
        mem_controller->WriteByte(address, value); return; 
    }

    global_counter++;
    uint64_t tag, index, offset;
    get_address_components(address, tag, index, offset);
    CacheSet& set = sets[index];

    // Searching for a hit.
    for (auto& line : set.lines) {
        if (line.state != CacheLineState::Invalid && line.tag == tag) {
            line.data[offset] = value;
            line.state = CacheLineState::Dirty;

            if (config.replacement_policy == ReplacementPolicy::LRU) {
                line.timestamp = global_counter;
            }
            
            if (config.write_hit_policy == WriteHitPolicy::WriteThrough) {
                 mem_controller->WriteByte(address, value);
            }
            return;
        }
    }

    // Write No-allocate, If miss.
    mem_controller->WriteByte(address, value);
}

void Cache::Flush() {
    for(auto& set : sets) {
        for(auto& line : set.lines) {
            line.state = CacheLineState::Invalid;
            line.tag = 0;
            line.timestamp = 0;
        }
    }
    // reset stats
    stats = {0, 0, 0};
}

void Cache::PrintStats() {
    std::cout << "Cache Statistics:\n";
    std::cout << "  Configuration: " << config.associativity << "-Way Associative\n";
    std::cout << "  Accesses: " << stats.accesses << "\n";
    std::cout << "  Hits:     " << stats.hits << "\n";
    std::cout << "  Misses:   " << stats.misses << "\n";
    
    float hitrate = (stats.accesses > 0) ? ((float)stats.hits / stats.accesses) * 100.0f : 0.0f;
    std::cout << "  Hit Rate: " << hitrate << "%\n";
}

}