
#pragma once

#include "banker.h"

namespace osdlk {

struct DetectionResult {
    bool hasDeadlock = false;
    std::vector<std::size_t> deadlockedProcesses;
    std::vector<std::size_t> completionSequence;
    std::vector<TraceStep> trace;
    Vector finalWork;
    std::vector<bool> finish;
};

DetectionResult detectDeadlock(
    const DetectionInput& input
);

}
