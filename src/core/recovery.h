
#pragma once

#include "detection.h"

namespace osdlk {

struct RecoveryResult {
    bool success = false;
    std::string terminatedProcessId;
    Vector releasedResources;

    DetectionInput stateAfter;
    DetectionResult detectionAfter;
};

RecoveryResult terminateProcess(
    const DetectionInput& input,
    std::size_t processIndex
);

}
