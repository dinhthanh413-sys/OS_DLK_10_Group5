
#pragma once

#include "types.h"
#include <cstddef>

namespace osdlk {

struct TraceStep {
    std::size_t processIndex;
    Vector workBefore;
    Vector workAfter;
    std::vector<bool> finish;
};

struct SafetyResult {
    bool safe = false;
    Matrix need;
    std::vector<std::size_t> safeSequence;
    std::vector<TraceStep> trace;
};

enum class RequestStatus {
    Granted,
    InvalidRequest,
    ExceedsNeed,
    InsufficientAvailable,
    UnsafeState
};

struct RequestResult {
    RequestStatus status;
    BankerInput stateAfter;
    SafetyResult safety;
};
SafetyResult checkSafety(const BankerInput& input);
RequestResult requestResources(
    const BankerInput& input,
    std::size_t processIndex,
    const Vector& request
);

}