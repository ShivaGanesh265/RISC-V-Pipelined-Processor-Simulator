#ifndef PIPELINE_CONFIG_H
#define PIPELINE_CONFIG_H

#include "config.h"

enum class PipelineMode {
    Base,
    JustPipeline,
    StallOnly,
    Forwarding,
    BranchPrediction,
    StaticBranchPrediction,
    DynamicBranchPrediction
};

#endif