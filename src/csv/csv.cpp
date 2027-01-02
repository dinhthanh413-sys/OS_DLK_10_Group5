#include "csv.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

namespace osdlk {
namespace {

bool isAsciiWhitespace(char ch) {
    return ch == ' ' || ch == '\t' || ch == '\n' ||
           ch == '\r' || ch == '\v' || ch == '\f';
}

std::string trim(const std::string& input) {
    std::size_t start = 0;
    while (start < input.size() && isAsciiWhitespace(input[start])) {
        ++start;
    }

    std::size_t end = input.size();
    while (end > start && isAsciiWhitespace(input[end - 1])) {
        --end;
    }

    return input.substr(start, end - start);
}

void stripUtf8Bom(std::string& line) {
    if (line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
        line.erase(0, 3);
    }
}

void stripTrailingCR(std::string& line) {
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
}

std::vector<std::string> splitCsvLine(const std::string& line) {
    std::vector<std::string> cells;
    std::size_t start = 0;
    while (true) {
        const std::size_t comma = line.find(',', start);
        if (comma == std::string::npos) {
            cells.push_back(trim(line.substr(start)));
            break;
        }
        cells.push_back(trim(line.substr(start, comma - start)));
        start = comma + 1;
    }
    return cells;
}

std::string formatContext(
    const std::string& section,
    const std::string& processId,
    const std::string& resourceId
) {
    return "(section=" + section +
           ", process_id=" + processId +
           ", resource_id=" + resourceId + ")";
}

std::string formatLineContext(
    std::size_t lineNumber,
    const std::string& section,
    const std::string& processId,
    const std::string& resourceId
) {
    return "(line=" + std::to_string(lineNumber) +
           ", section=" + section +
           ", process_id=" + processId +
           ", resource_id=" + resourceId + ")";
}

std::string getProcessLabel(const ResourceState& state, std::size_t index) {
    if (index < state.processIds.size() && !trim(state.processIds[index]).empty()) {
        return state.processIds[index];
    }
    return "row_" + std::to_string(index);
}

std::string getResourceLabel(const ResourceState& state, std::size_t index) {
    if (index < state.resourceIds.size() && !trim(state.resourceIds[index]).empty()) {
        return state.resourceIds[index];
    }
    return "col_" + std::to_string(index);
}

Resource parseNonNegativeResource(
    const std::string& cell,
    std::size_t lineNumber,
    const std::string& section,
    const std::string& processId,
    const std::string& resourceId
) {
    const std::string ctx = formatLineContext(lineNumber, section, processId, resourceId);

    if (cell.empty()) {
        throw std::runtime_error("Empty resource value " + ctx);
    }

    if (cell[0] == '-') {
        const bool restAreDigits = cell.size() > 1 && std::all_of(
            cell.begin() + 1,
            cell.end(),
            [](char ch) { return ch >= '0' && ch <= '9'; }
        );
        if (restAreDigits) {
            throw std::runtime_error(
                "Negative resource value '" + cell + "' is not allowed " + ctx
            );
        }
        throw std::runtime_error(
            "Invalid non-negative integer '" + cell + "' " + ctx
        );
    }

    constexpr Resource kMax = std::numeric_limits<Resource>::max();
    Resource value = 0;

    for (char ch : cell) {
        if (ch < '0' || ch > '9') {
            throw std::runtime_error(
                "Invalid non-negative integer '" + cell + "' " + ctx
            );
        }
        const Resource digit = static_cast<Resource>(ch - '0');
        if (value > (kMax - digit) / 10) {
            throw std::runtime_error(
                "Resource value overflows int64_t: '" + cell + "' " + ctx
            );
        }
        value = value * 10 + digit;
    }

    return value;
}

struct ParsedResourceCsv {
    ResourceState state;
    Matrix secondary;
};

ParsedResourceCsv parseResourceCsv(
    const std::filesystem::path& path,
    const std::string& secondarySection
) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open CSV file: " + path.string());
    }

    ParsedResourceCsv parsed;
    bool hasHeader = false;
    bool hasAvailable = false;
    std::size_t resourceCount = 0;

    std::unordered_set<std::string> allocationIds;
    std::unordered_set<std::string> secondaryIds;
    std::vector<std::string> secondaryProcessIds;

    std::string line;
    std::size_t lineNumber = 0;

    while (std::getline(file, line)) {
        ++lineNumber;
        if (lineNumber == 1) {
            stripUtf8Bom(line);
        }
        stripTrailingCR(line);

        if (trim(line).empty()) {
            continue;
        }

        const std::vector<std::string> cells = splitCsvLine(line);

        if (!hasHeader) {
            if (cells.size() < 2 || cells[0] != "section" || cells[1] != "process_id") {
                throw std::runtime_error(
                    "Invalid CSV header (expected section,process_id,<R0>,...) at line " +
                    std::to_string(lineNumber)
                );
            }
            if (cells.size() == 2) {
                throw std::runtime_error(
                    "CSV header must contain at least one resource column (m >= 1) at line " +
                    std::to_string(lineNumber)
                );
            }

            std::unordered_set<std::string> seenResources;
            for (std::size_t j = 2; j < cells.size(); ++j) {
                if (cells[j].empty()) {
                    throw std::runtime_error(
                        "Empty resource_id in CSV header at column " +
                        std::to_string(j) + ", line " + std::to_string(lineNumber)
                    );
                }
                if (!seenResources.insert(cells[j]).second) {
                    throw std::runtime_error(
                        "Duplicate resource_id '" + cells[j] + "' in CSV header at line " +
                        std::to_string(lineNumber)
                    );
                }
                parsed.state.resourceIds.push_back(cells[j]);
            }

            resourceCount = parsed.state.resourceIds.size();
            hasHeader = true;
            continue;
        }

        const std::string& section = cells[0];
        const std::size_t expectedColumns = 2 + resourceCount;

        if (section != "AVAILABLE" && section != "ALLOCATION" && section != secondarySection) {
            throw std::runtime_error(
                "Invalid section '" + section + "' (expected AVAILABLE, ALLOCATION, or " +
                secondarySection + ") at line " + std::to_string(lineNumber)
            );
        }

        if (cells.size() != expectedColumns) {
            const std::string procId = cells.size() > 1 ? cells[1] : "";
            throw std::runtime_error(
                "Invalid column count (got " + std::to_string(cells.size()) +
                ", expected " + std::to_string(expectedColumns) + ") " +
                formatLineContext(lineNumber, section, procId, "")
            );
        }

        const std::string& processId = cells[1];

        auto parseRowValues = [&](const std::string& procLabel) {
            Vector row;
            row.reserve(resourceCount);
            for (std::size_t j = 0; j < resourceCount; ++j) {
                row.push_back(parseNonNegativeResource(
                    cells[2 + j],
                    lineNumber,
                    section,
                    procLabel,
                    parsed.state.resourceIds[j]
                ));
            }
            return row;
        };

        if (section == "AVAILABLE") {
            if (hasAvailable) {
                throw std::runtime_error(
                    "Duplicate AVAILABLE row at line " + std::to_string(lineNumber)
                );
            }
            if (!processId.empty()) {
                throw std::runtime_error(
                    "AVAILABLE row must have empty process_id (got '" + processId +
                    "') at line " + std::to_string(lineNumber)
                );
            }
            parsed.state.available = parseRowValues("");
            hasAvailable = true;
        } else if (section == "ALLOCATION") {
            if (processId.empty()) {
                throw std::runtime_error(
                    "Empty process_id in section ALLOCATION at line " +
                    std::to_string(lineNumber)
                );
            }
            if (!allocationIds.insert(processId).second) {
                throw std::runtime_error(
                    "Duplicate process_id '" + processId + "' in section ALLOCATION " +
                    formatLineContext(lineNumber, section, processId, "")
                );
            }
            parsed.state.processIds.push_back(processId);
            parsed.state.allocation.push_back(parseRowValues(processId));
        } else {
            if (processId.empty()) {
                throw std::runtime_error(
                    "Empty process_id in section " + secondarySection +
                    " at line " + std::to_string(lineNumber)
                );
            }
            if (!secondaryIds.insert(processId).second) {
                throw std::runtime_error(
                    "Duplicate process_id '" + processId + "' in section " +
                    secondarySection + " " +
                    formatLineContext(lineNumber, section, processId, "")
                );
            }
            secondaryProcessIds.push_back(processId);
            parsed.secondary.push_back(parseRowValues(processId));
        }
    }

    if (file.bad()) {
        throw std::runtime_error("I/O error while reading CSV file: " + path.string());
    }

    if (!hasHeader) {
        throw std::runtime_error("CSV file is empty or missing header: " + path.string());
    }
    if (!hasAvailable) {
        throw std::runtime_error("Missing required AVAILABLE section in CSV file");
    }
    if (parsed.state.processIds.empty()) {
        throw std::runtime_error("Missing required ALLOCATION section in CSV file");
    }
    if (secondaryProcessIds.empty()) {
        throw std::runtime_error(
            "Missing required " + secondarySection + " section in CSV file"
        );
    }

    if (secondaryProcessIds.size() != parsed.state.processIds.size()) {
        throw std::runtime_error(
            "Section " + secondarySection + " row count (" +
            std::to_string(secondaryProcessIds.size()) +
            ") does not match ALLOCATION row count (" +
            std::to_string(parsed.state.processIds.size()) + ")"
        );
    }

    for (std::size_t i = 0; i < parsed.state.processIds.size(); ++i) {
        if (secondaryProcessIds[i] != parsed.state.processIds[i]) {
            throw std::runtime_error(
                "Process ID order/set mismatch between ALLOCATION and " +
                secondarySection + " at row " + std::to_string(i) +
                " (expected '" + parsed.state.processIds[i] +
                "', got '" + secondaryProcessIds[i] + "')"
            );
        }
    }

    return parsed;
}

void checkMatrix(
    const Matrix& matrix,
    const ResourceState& state,
    const std::string& section,
    ValidationResult& result
) {
    const std::size_t n = state.processIds.size();
    const std::size_t m = state.resourceIds.size();

    if (matrix.size() != n) {
        result.errors.push_back(
            formatContext(section, "", "") + ": row count (" +
            std::to_string(matrix.size()) + ") does not match process count (" +
            std::to_string(n) + ")"
        );
    }

    for (std::size_t i = 0; i < matrix.size(); ++i) {
        const std::string procLabel = getProcessLabel(state, i);
        if (matrix[i].size() != m) {
            result.errors.push_back(
                formatContext(section, procLabel, "") + ": column count (" +
                std::to_string(matrix[i].size()) + ") does not match resource count (" +
                std::to_string(m) + ")"
            );
        }

        for (std::size_t j = 0; j < matrix[i].size(); ++j) {
            if (matrix[i][j] < 0) {
                const std::string resLabel = getResourceLabel(state, j);
                result.errors.push_back(
                    formatContext(section, procLabel, resLabel) +
                    ": value must be >= 0 (got " +
                    std::to_string(matrix[i][j]) + ")"
                );
            }
        }
    }
}

void validateCommonState(
    const ResourceState& state,
    const Matrix& secondary,
    const std::string& secondarySection,
    ValidationResult& result
) {
    const std::size_t m = state.resourceIds.size();
    const std::size_t n = state.processIds.size();

    if (m == 0) {
        result.errors.push_back(
            formatContext("HEADER", "", "") + ": resourceIds must not be empty (m >= 1)"
        );
    } else {
        std::unordered_set<std::string> seenResources;
        for (std::size_t j = 0; j < m; ++j) {
            const std::string& resId = state.resourceIds[j];
            if (trim(resId).empty()) {
                result.errors.push_back(
                    formatContext("HEADER", "", "col_" + std::to_string(j)) +
                    ": resource_id must not be empty"
                );
            } else if (!seenResources.insert(resId).second) {
                result.errors.push_back(
                    formatContext("HEADER", "", resId) +
                    ": duplicate resource_id"
                );
            }
        }
    }

    if (n == 0) {
        result.errors.push_back(
            formatContext("ALLOCATION", "", "") + ": processIds must not be empty (n >= 1)"
        );
    } else {
        std::unordered_set<std::string> seenProcesses;
        for (std::size_t i = 0; i < n; ++i) {
            const std::string& procId = state.processIds[i];
            if (trim(procId).empty()) {
                result.errors.push_back(
                    formatContext("ALLOCATION", "row_" + std::to_string(i), "") +
                    ": process_id must not be empty"
                );
            } else if (!seenProcesses.insert(procId).second) {
                result.errors.push_back(
                    formatContext("ALLOCATION", procId, "") +
                    ": duplicate process_id"
                );
            }
        }
    }

    if (state.available.size() != m) {
        result.errors.push_back(
            formatContext("AVAILABLE", "", "") + ": available size (" +
            std::to_string(state.available.size()) + ") does not match resource count (" +
            std::to_string(m) + ")"
        );
    }

    for (std::size_t j = 0; j < state.available.size(); ++j) {
        if (state.available[j] < 0) {
            const std::string resLabel = getResourceLabel(state, j);
            result.errors.push_back(
                formatContext("AVAILABLE", "", resLabel) +
                ": value must be >= 0 (got " +
                std::to_string(state.available[j]) + ")"
            );
        }
    }

    checkMatrix(state.allocation, state, "ALLOCATION", result);
    checkMatrix(secondary, state, secondarySection, result);
}

std::string boolToString(bool value) {
    return value ? "true" : "false";
}

std::string joinStrings(const std::vector<std::string>& values) {
    std::string out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            out.push_back(';');
        }
        out += values[i];
    }
    return out;
}

std::string joinIndices(const std::vector<std::size_t>& values) {
    std::string out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            out.push_back(';');
        }
        out += std::to_string(values[i]);
    }
    return out;
}

std::string joinVector(const Vector& values) {
    std::string out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            out.push_back(';');
        }
        out += std::to_string(values[i]);
    }
    return out;
}

std::string joinBoolVector(const std::vector<bool>& values) {
    std::string out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            out.push_back(';');
        }
        out += values[i] ? "true" : "false";
    }
    return out;
}

std::string escapeCsvValue(const std::string& value) {
    const bool needsQuotes = value.find_first_of(",\"\n\r") != std::string::npos;
    if (!needsQuotes) {
        return value;
    }

    std::string escaped;
    escaped.reserve(value.size() + 2);
    escaped.push_back('"');
    for (char ch : value) {
        if (ch == '"') {
            escaped.push_back('"');
        }
        escaped.push_back(ch);
    }
    escaped.push_back('"');
    return escaped;
}

void writeCsvField(std::ostream& out, const std::string& field, const std::string& value) {
    out << field << ',' << escapeCsvValue(value) << '\n';
}

void writeMatrixRows(std::ostream& out, const std::string& prefix, const Matrix& matrix) {
    writeCsvField(out, prefix + "_row_count", std::to_string(matrix.size()));
    for (std::size_t i = 0; i < matrix.size(); ++i) {
        writeCsvField(out, prefix + "_row_" + std::to_string(i), joinVector(matrix[i]));
    }
}

void writeTraceRows(
    std::ostream& out,
    const std::string& prefix,
    const std::vector<TraceStep>& trace
) {
    writeCsvField(out, prefix + "_count", std::to_string(trace.size()));
    for (std::size_t i = 0; i < trace.size(); ++i) {
        const std::string stepPrefix = prefix + "_" + std::to_string(i);
        writeCsvField(out, stepPrefix + "_process_index", std::to_string(trace[i].processIndex));
        writeCsvField(out, stepPrefix + "_work_before", joinVector(trace[i].workBefore));
        writeCsvField(out, stepPrefix + "_work_after", joinVector(trace[i].workAfter));
        writeCsvField(out, stepPrefix + "_finish", joinBoolVector(trace[i].finish));
    }
}

std::ofstream openOutputCsv(const std::filesystem::path& path) {
    if (path.empty()) {
        throw std::runtime_error("Output CSV path is empty");
    }

    std::error_code ec;
    if (std::filesystem::is_directory(path, ec)) {
        throw std::runtime_error("Output CSV path is a directory: " + path.string());
    }

    const std::filesystem::path parent = path.parent_path();
    if (!parent.empty()) {
        std::error_code parentEc;
        if (!std::filesystem::exists(parent, parentEc) || parentEc) {
            throw std::runtime_error(
                "Output directory does not exist: " + parent.string()
            );
        }
        if (!std::filesystem::is_directory(parent, parentEc)) {
            throw std::runtime_error(
                "Output parent path is not a directory: " + parent.string()
            );
        }
    }

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open CSV file for writing: " + path.string());
    }

    return file;
}

void finishOutputCsv(std::ofstream& file, const std::filesystem::path& path) {
    file.flush();
    if (!file.good()) {
        throw std::runtime_error("I/O error while writing CSV file: " + path.string());
    }
}

}

ValidationResult validateBankerInput(const BankerInput& input) {
    ValidationResult result;
    validateCommonState(input.state, input.max, "MAX", result);

    const std::size_t rowLimit = std::min({
        input.state.processIds.size(),
        input.state.allocation.size(),
        input.max.size()
    });
    const std::size_t m = input.state.resourceIds.size();

    for (std::size_t i = 0; i < rowLimit; ++i) {
        const std::size_t colLimit = std::min({
            m,
            input.state.allocation[i].size(),
            input.max[i].size()
        });
        const std::string procLabel = getProcessLabel(input.state, i);

        for (std::size_t j = 0; j < colLimit; ++j) {
            const Resource allocVal = input.state.allocation[i][j];
            const Resource maxVal = input.max[i][j];
            if (allocVal > maxVal) {
                const std::string resLabel = getResourceLabel(input.state, j);
                result.errors.push_back(
                    formatContext("MAX", procLabel, resLabel) +
                    ": allocation (" + std::to_string(allocVal) +
                    ") > max (" + std::to_string(maxVal) + ")"
                );
            }
        }
    }

    result.valid = result.errors.empty();
    return result;
}

ValidationResult validateDetectionInput(const DetectionInput& input) {
    ValidationResult result;
    validateCommonState(input.state, input.request, "REQUEST", result);
    result.valid = result.errors.empty();
    return result;
}

BankerInput importBankerCSV(const std::filesystem::path& path) {
    ParsedResourceCsv parsed = parseResourceCsv(path, "MAX");
    BankerInput input;
    input.state = std::move(parsed.state);
    input.max = std::move(parsed.secondary);
    return input;
}

DetectionInput importDetectionCSV(const std::filesystem::path& path) {
    ParsedResourceCsv parsed = parseResourceCsv(path, "REQUEST");
    DetectionInput input;
    input.state = std::move(parsed.state);
    input.request = std::move(parsed.secondary);
    return input;
}

void exportBankerCSV(
    const SafetyResult& result,
    const std::filesystem::path& path
) {
    std::ofstream file = openOutputCsv(path);
    writeCsvField(file, "field", "value");
    writeCsvField(file, "safe", boolToString(result.safe));
    writeCsvField(file, "safe_sequence", joinIndices(result.safeSequence));
    writeMatrixRows(file, "need", result.need);
    writeTraceRows(file, "trace", result.trace);
    finishOutputCsv(file, path);
}

void exportDetectionCSV(
    const DetectionResult& result,
    const std::filesystem::path& path
) {
    std::ofstream file = openOutputCsv(path);
    writeCsvField(file, "field", "value");
    writeCsvField(file, "has_deadlock", boolToString(result.hasDeadlock));
    writeCsvField(file, "deadlocked_processes", joinIndices(result.deadlockedProcesses));
    writeCsvField(file, "completion_sequence", joinIndices(result.completionSequence));
    writeCsvField(file, "final_work", joinVector(result.finalWork));
    writeCsvField(file, "finish", joinBoolVector(result.finish));
    writeTraceRows(file, "trace", result.trace);
    finishOutputCsv(file, path);
}

void exportRecoveryCSV(
    const RecoveryResult& result,
    const std::filesystem::path& path
) {
    std::ofstream file = openOutputCsv(path);
    writeCsvField(file, "field", "value");
    writeCsvField(file, "success", boolToString(result.success));
    writeCsvField(file, "terminated_process_id", result.terminatedProcessId);
    writeCsvField(file, "released_resources", joinVector(result.releasedResources));
    writeCsvField(file, "state_after_process_ids", joinStrings(result.stateAfter.state.processIds));
    writeCsvField(file, "state_after_resource_ids", joinStrings(result.stateAfter.state.resourceIds));
    writeCsvField(file, "state_after_available", joinVector(result.stateAfter.state.available));
    writeMatrixRows(file, "state_after_allocation", result.stateAfter.state.allocation);
    writeMatrixRows(file, "state_after_request", result.stateAfter.request);
    writeCsvField(file, "detection_after_has_deadlock", boolToString(result.detectionAfter.hasDeadlock));
    writeCsvField(
        file,
        "detection_after_deadlocked_processes",
        joinIndices(result.detectionAfter.deadlockedProcesses)
    );
    writeCsvField(
        file,
        "detection_after_completion_sequence",
        joinIndices(result.detectionAfter.completionSequence)
    );
    writeCsvField(file, "detection_after_final_work", joinVector(result.detectionAfter.finalWork));
    writeCsvField(file, "detection_after_finish", joinBoolVector(result.detectionAfter.finish));
    writeTraceRows(file, "detection_after_trace", result.detectionAfter.trace);
    finishOutputCsv(file, path);
}

}