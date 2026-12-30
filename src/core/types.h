
#pragma once

#include <vector>
#include <string>
#include <cstdint>

namespace osdlk {

using Resource = std::int64_t;
using Vector = std::vector<Resource>;
using Matrix = std::vector<Vector>;

struct ResourceState {
    std::vector<std::string> processIds;
    std::vector<std::string> resourceIds;

    Vector available;
    Matrix allocation;
};

struct BankerInput {
    ResourceState state;
    Matrix max;
};

struct DetectionInput {
    ResourceState state;
    Matrix request;
};

}
