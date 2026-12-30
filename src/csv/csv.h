
#pragma once

#include "../core/types.h"
#include "../core/recovery.h"
#include <filesystem>

namespace osdlk {

struct ValidationResult {
    bool valid = false;
    std::vector<std::string> errors;
};

ValidationResult validateBankerInput(
    const BankerInput& input
);

ValidationResult validateDetectionInput(
    const DetectionInput& input
);

BankerInput importBankerCSV(
    const std::filesystem::path& path
);

DetectionInput importDetectionCSV(
    const std::filesystem::path& path
);

void exportBankerCSV(
    const SafetyResult& result,
    const std::filesystem::path& path
);

void exportDetectionCSV(
    const DetectionResult& result,
    const std::filesystem::path& path
);

void exportRecoveryCSV(
    const RecoveryResult& result,
    const std::filesystem::path& path
);

}
