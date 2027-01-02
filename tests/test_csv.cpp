#include "csv/csv.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;
using namespace osdlk;

namespace {

struct TestRecord {
    std::string id;
    std::string name;
    std::string expected;
    std::string actual;
    bool passed = false;
};

bool contains(const std::string& text, const std::string& sub) {
    return text.find(sub) != std::string::npos;
}

std::string joinErrors(const std::vector<std::string>& errors) {
    std::string out;
    for (std::size_t i = 0; i < errors.size(); ++i) {
        if (i > 0) out += " | ";
        out += errors[i];
    }
    return out;
}

std::string readFileAll(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        throw std::runtime_error("Cannot open exported CSV for verification: " + path.string());
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

fs::path findDataDir(const std::string& cliDir) {
    std::vector<fs::path> candidates;
    if (!cliDir.empty()) {
        candidates.emplace_back(cliDir);
    }
    candidates.emplace_back("data");
    candidates.emplace_back("../data");
    candidates.emplace_back("../../data");
    candidates.emplace_back("../../../data");
    candidates.emplace_back(fs::path(__FILE__).parent_path().parent_path() / "data");

    for (const auto& candidate : candidates) {
        std::error_code ec;
        if (fs::is_directory(candidate, ec) &&
            fs::exists(candidate / "banker_valid_safe.csv", ec)) {
            return candidate;
        }
    }
    throw std::runtime_error("Cannot locate data/ directory containing sample CSV files");
}

struct TempDir {
    fs::path path;

    TempDir() {
        path = fs::temp_directory_path() / "osdlk_csv_unit_tests_tmp";
        std::error_code ec;
        fs::remove_all(path, ec);
        fs::create_directories(path, ec);
    }

    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }

    fs::path write(const std::string& filename, const std::string& content) const {
        const fs::path filePath = path / filename;
        std::ofstream out(filePath, std::ios::binary);
        out << content;
        return filePath;
    }
};

template <typename Fn>
void runThrowTest(
    std::vector<TestRecord>& records,
    const std::string& id,
    const std::string& name,
    const std::string& expectedDesc,
    const std::string& expectedKeyword,
    Fn&& fn
) {
    TestRecord rec{id, name, expectedDesc, "", false};
    try {
        fn();
        rec.actual = "No exception thrown";
        rec.passed = false;
    } catch (const std::runtime_error& ex) {
        rec.actual = std::string("runtime_error: ") + ex.what();
        rec.passed = expectedKeyword.empty() || contains(ex.what(), expectedKeyword);
    } catch (const std::exception& ex) {
        rec.actual = std::string("unexpected exception: ") + ex.what();
        rec.passed = false;
    }
    records.push_back(std::move(rec));
}

template <typename Fn>
void runBoolTest(
    std::vector<TestRecord>& records,
    const std::string& id,
    const std::string& name,
    const std::string& expectedDesc,
    Fn&& fn
) {
    TestRecord rec{id, name, expectedDesc, "", false};
    try {
        rec.passed = fn(rec.actual);
    } catch (const std::exception& ex) {
        rec.actual = std::string("unexpected exception: ") + ex.what();
        rec.passed = false;
    }
    records.push_back(std::move(rec));
}

SafetyResult makeSampleBankerSafe() {
    SafetyResult res;
    res.safe = true;
    res.need = {
        {7, 4, 3},
        {1, 2, 2},
        {6, 0, 0},
        {0, 1, 1},
        {4, 3, 1}
    };
    res.safeSequence = {1, 3, 4, 0, 2};
    res.trace = {
        {1, {3, 3, 2}, {5, 3, 2}, {false, true, false, false, false}},
        {3, {5, 3, 2}, {7, 4, 3}, {false, true, false, true, false}},
        {4, {7, 4, 3}, {7, 4, 5}, {false, true, false, true, true}},
        {0, {7, 4, 5}, {7, 5, 5}, {true, true, false, true, true}},
        {2, {7, 5, 5}, {10, 5, 7}, {true, true, true, true, true}}
    };
    return res;
}

SafetyResult makeSampleBankerUnsafe() {
    SafetyResult res;
    res.safe = false;
    res.need = {
        {2, 1},
        {2, 1}
    };
    return res;
}

DetectionResult makeSampleDetectionNoDeadlock() {
    DetectionResult res;
    res.hasDeadlock = false;
    res.completionSequence = {0, 2, 3, 4, 1};
    res.finalWork = {7, 2, 6};
    res.finish = {true, true, true, true, true};
    res.trace = {
        {0, {0, 0, 0}, {0, 1, 0}, {true, false, false, false, false}},
        {2, {0, 1, 0}, {3, 1, 3}, {true, false, true, false, false}},
        {3, {3, 1, 3}, {5, 2, 4}, {true, false, true, true, false}},
        {4, {5, 2, 4}, {5, 2, 6}, {true, false, true, true, true}},
        {1, {5, 2, 6}, {7, 2, 6}, {true, true, true, true, true}}
    };
    return res;
}

DetectionResult makeSampleDetectionDeadlock() {
    DetectionResult res;
    res.hasDeadlock = true;
    res.deadlockedProcesses = {1, 2, 3, 4};
    res.completionSequence = {0};
    res.finalWork = {0, 1, 0};
    res.finish = {true, false, false, false, false};
    res.trace = {
        {0, {0, 0, 0}, {0, 1, 0}, {true, false, false, false, false}}
    };
    return res;
}

RecoveryResult makeSampleRecoverySuccess() {
    RecoveryResult res;
    res.success = true;
    res.terminatedProcessId = "P2";
    res.releasedResources = {3, 0, 3};
    res.stateAfter.state.processIds = {"P0", "P1", "P3", "P4"};
    res.stateAfter.state.resourceIds = {"A", "B", "C"};
    res.stateAfter.state.available = {3, 0, 3};
    res.stateAfter.state.allocation = {
        {0, 1, 0},
        {2, 0, 0},
        {2, 1, 1},
        {0, 0, 2}
    };
    res.stateAfter.request = {
        {0, 0, 0},
        {2, 0, 2},
        {1, 0, 0},
        {0, 0, 2}
    };
    res.detectionAfter.hasDeadlock = false;
    res.detectionAfter.completionSequence = {0, 1, 2, 3};
    res.detectionAfter.finalWork = {7, 2, 6};
    res.detectionAfter.finish = {true, true, true, true};
    res.detectionAfter.trace = {
        {0, {3, 0, 3}, {3, 1, 3}, {true, false, false, false}},
        {1, {3, 1, 3}, {5, 1, 3}, {true, true, false, false}},
        {2, {5, 1, 3}, {7, 2, 4}, {true, true, true, false}},
        {3, {7, 2, 4}, {7, 2, 6}, {true, true, true, true}}
    };
    return res;
}

}

int main(int argc, char** argv) {
    std::string cliDataDir;
    fs::path sampleOutDir;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--write-samples" && i + 1 < argc) {
            sampleOutDir = argv[++i];
        } else if (cliDataDir.empty()) {
            cliDataDir = arg;
        }
    }

    std::vector<TestRecord> records;

    fs::path dataDir;
    try {
        dataDir = findDataDir(cliDataDir);
    } catch (const std::exception& ex) {
        std::cerr << "[FATAL] " << ex.what() << "\n";
        return 1;
    }

    std::cout << "Using data directory: " << dataDir.string() << "\n\n";

    runBoolTest(records, "T01", "banker_valid_safe.csv",
        "PASS import + validate (5 procs, A/B/C, avail=3,3,2)",
        [&](std::string& actual) {
            BankerInput in = importBankerCSV(dataDir / "banker_valid_safe.csv");
            ValidationResult vr = validateBankerInput(in);
            const bool ok = vr.valid &&
                in.state.processIds.size() == 5 &&
                in.state.resourceIds == std::vector<std::string>{"A", "B", "C"} &&
                in.state.available == Vector{3, 3, 2};
            actual = vr.valid
                ? "PASS (n=" + std::to_string(in.state.processIds.size()) +
                  ", m=" + std::to_string(in.state.resourceIds.size()) + ")"
                : "FAIL: " + joinErrors(vr.errors);
            return ok;
        });

    runBoolTest(records, "T02", "banker_valid_unsafe.csv",
        "PASS import + validate (2 procs, A/B, avail=1,0)",
        [&](std::string& actual) {
            BankerInput in = importBankerCSV(dataDir / "banker_valid_unsafe.csv");
            ValidationResult vr = validateBankerInput(in);
            const bool ok = vr.valid &&
                in.state.processIds.size() == 2 &&
                in.state.resourceIds == std::vector<std::string>{"A", "B"} &&
                in.state.available == Vector{1, 0};
            actual = vr.valid
                ? "PASS (n=" + std::to_string(in.state.processIds.size()) +
                  ", m=" + std::to_string(in.state.resourceIds.size()) + ")"
                : "FAIL: " + joinErrors(vr.errors);
            return ok;
        });

    runBoolTest(records, "T03", "banker_boundary_zero.csv",
        "PASS import + validate (P0, R0, all 0)",
        [&](std::string& actual) {
            BankerInput in = importBankerCSV(dataDir / "banker_boundary_zero.csv");
            ValidationResult vr = validateBankerInput(in);
            const bool ok = vr.valid &&
                in.state.processIds == std::vector<std::string>{"P0"} &&
                in.state.resourceIds == std::vector<std::string>{"R0"} &&
                in.state.available == Vector{0} &&
                in.state.allocation == Matrix{{0}} &&
                in.max == Matrix{{0}};
            actual = vr.valid ? "PASS (P0, R0, all 0)" : "FAIL: " + joinErrors(vr.errors);
            return ok;
        });

    runThrowTest(records, "T04", "banker_invalid_negative.csv",
        "FAIL import (negative value)",
        "Negative",
        [&]() { (void)importBankerCSV(dataDir / "banker_invalid_negative.csv"); });

    runThrowTest(records, "T05", "banker_invalid_non_numeric.csv",
        "FAIL import (non-numeric value)",
        "Invalid non-negative integer",
        [&]() { (void)importBankerCSV(dataDir / "banker_invalid_non_numeric.csv"); });

    runThrowTest(records, "T06", "banker_invalid_dimensions.csv",
        "FAIL import (column count mismatch)",
        "Invalid column count",
        [&]() { (void)importBankerCSV(dataDir / "banker_invalid_dimensions.csv"); });

    runBoolTest(records, "T07", "banker_invalid_alloc_gt_max.csv",
        "PASS import, FAIL validate (P0, A: allocation > max)",
        [&](std::string& actual) {
            BankerInput in = importBankerCSV(dataDir / "banker_invalid_alloc_gt_max.csv");
            ValidationResult vr = validateBankerInput(in);
            const std::string joined = joinErrors(vr.errors);
            actual = vr.valid ? "Unexpected valid=true" : "valid=false: " + joined;
            return !vr.valid &&
                   contains(joined, "P0") &&
                   contains(joined, "A") &&
                   contains(joined, ">");
        });

    runThrowTest(records, "T08", "banker_invalid_duplicate_id.csv",
        "FAIL import (duplicate process_id)",
        "Duplicate process_id",
        [&]() { (void)importBankerCSV(dataDir / "banker_invalid_duplicate_id.csv"); });

    runBoolTest(records, "T09", "detection_valid_no_deadlock.csv",
        "PASS import + validate (5 procs, A/B/C, avail=0,0,0)",
        [&](std::string& actual) {
            DetectionInput in = importDetectionCSV(dataDir / "detection_valid_no_deadlock.csv");
            ValidationResult vr = validateDetectionInput(in);
            const bool ok = vr.valid &&
                in.state.processIds.size() == 5 &&
                in.state.resourceIds == std::vector<std::string>{"A", "B", "C"} &&
                in.state.available == Vector{0, 0, 0};
            actual = vr.valid
                ? "PASS (n=" + std::to_string(in.state.processIds.size()) +
                  ", m=" + std::to_string(in.state.resourceIds.size()) + ")"
                : "FAIL: " + joinErrors(vr.errors);
            return ok;
        });

    runBoolTest(records, "T10", "detection_valid_deadlock.csv",
        "PASS import + validate (5 procs, A/B/C, avail=0,0,0)",
        [&](std::string& actual) {
            DetectionInput in = importDetectionCSV(dataDir / "detection_valid_deadlock.csv");
            ValidationResult vr = validateDetectionInput(in);
            const bool ok = vr.valid &&
                in.state.processIds.size() == 5 &&
                in.state.resourceIds == std::vector<std::string>{"A", "B", "C"} &&
                in.state.available == Vector{0, 0, 0};
            actual = vr.valid
                ? "PASS (n=" + std::to_string(in.state.processIds.size()) +
                  ", m=" + std::to_string(in.state.resourceIds.size()) + ")"
                : "FAIL: " + joinErrors(vr.errors);
            return ok;
        });

    runBoolTest(records, "T11", "detection_boundary_zero_alloc.csv",
        "PASS import + validate (P0 alloc=0,0 request=5,5)",
        [&](std::string& actual) {
            DetectionInput in = importDetectionCSV(dataDir / "detection_boundary_zero_alloc.csv");
            ValidationResult vr = validateDetectionInput(in);
            auto it = std::find(in.state.processIds.begin(), in.state.processIds.end(), "P0");
            bool p0Match = false;
            if (it != in.state.processIds.end()) {
                const std::size_t idx = static_cast<std::size_t>(it - in.state.processIds.begin());
                p0Match = (in.state.allocation[idx] == Vector{0, 0} &&
                           in.request[idx] == Vector{5, 5});
            }
            actual = vr.valid
                ? "PASS (n=" + std::to_string(in.state.processIds.size()) +
                  ", p0Match=" + (p0Match ? "true" : "false") + ")"
                : "FAIL: " + joinErrors(vr.errors);
            return vr.valid && p0Match;
        });

    runThrowTest(records, "T12", "detection_invalid_wrong_section.csv",
        "FAIL import (wrong section MAX in Detection)",
        "Invalid section",
        [&]() { (void)importDetectionCSV(dataDir / "detection_invalid_wrong_section.csv"); });

    runBoolTest(records, "V01", "validate: empty resourceIds (m=0)",
        "FAIL validate (m >= 1)",
        [](std::string& actual) {
            BankerInput in;
            in.state.processIds = {"P0"};
            ValidationResult vr = validateBankerInput(in);
            actual = joinErrors(vr.errors);
            return !vr.valid && contains(actual, "m >= 1");
        });

    runBoolTest(records, "V02", "validate: empty processIds (n=0)",
        "FAIL validate (n >= 1)",
        [](std::string& actual) {
            DetectionInput in;
            in.state.resourceIds = {"A"};
            in.state.available = {0};
            ValidationResult vr = validateDetectionInput(in);
            actual = joinErrors(vr.errors);
            return !vr.valid && contains(actual, "n >= 1");
        });

    runBoolTest(records, "V03", "validate: duplicate & empty IDs",
        "FAIL validate (empty/duplicate resource & process IDs)",
        [](std::string& actual) {
            BankerInput in;
            in.state.resourceIds = {"A", "A", ""};
            in.state.processIds = {"P0", "P0", " "};
            in.state.available = {1, 1, 1};
            in.state.allocation = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
            in.max = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
            ValidationResult vr = validateBankerInput(in);
            actual = joinErrors(vr.errors);
            return !vr.valid && vr.errors.size() >= 4;
        });

    runBoolTest(records, "V04", "validate: available size mismatch",
        "FAIL validate (available size != m)",
        [](std::string& actual) {
            DetectionInput in;
            in.state.resourceIds = {"A", "B"};
            in.state.processIds = {"P0"};
            in.state.available = {1};
            in.state.allocation = {{0, 0}};
            in.request = {{0, 0}};
            ValidationResult vr = validateDetectionInput(in);
            actual = joinErrors(vr.errors);
            return !vr.valid && contains(actual, "available size");
        });

    runBoolTest(records, "V05", "validate: matrix dimension mismatch",
        "FAIL validate (allocation/request rows/cols)",
        [](std::string& actual) {
            DetectionInput in;
            in.state.resourceIds = {"A", "B"};
            in.state.processIds = {"P0", "P1"};
            in.state.available = {1, 1};
            in.state.allocation = {{0}};
            in.request = {{0, 0}, {0}};
            ValidationResult vr = validateDetectionInput(in);
            actual = joinErrors(vr.errors);
            return !vr.valid && contains(actual, "row count") && contains(actual, "column count");
        });

    runBoolTest(records, "V06", "validate: negative values in struct",
        "FAIL validate (available/allocation/request < 0)",
        [](std::string& actual) {
            DetectionInput in;
            in.state.resourceIds = {"A"};
            in.state.processIds = {"P0"};
            in.state.available = {-1};
            in.state.allocation = {{-2}};
            in.request = {{-3}};
            ValidationResult vr = validateDetectionInput(in);
            actual = joinErrors(vr.errors);
            return !vr.valid && vr.errors.size() == 3;
        });

    TempDir tmp;

    runThrowTest(records, "S01", "missing file",
        "FAIL import (cannot open file)",
        "Cannot open CSV file",
        [&]() { (void)importBankerCSV(tmp.path / "does_not_exist.csv"); });

    runThrowTest(records, "S02", "empty file",
        "FAIL import (empty file)",
        "empty or missing header",
        [&]() { (void)importBankerCSV(tmp.write("empty.csv", "   \r\n\n")); });

    runBoolTest(records, "S03", "UTF-8 BOM + CRLF + blanks + spaces + INT64_MAX",
        "PASS import + validate",
        [&](std::string& actual) {
            const std::string csv =
                "\xEF\xBB\xBFsection , process_id , R0 \r\n"
                "\r\n"
                " AVAILABLE , , 9223372036854775807 \r\n"
                " ALLOCATION , P0 , 0 \r\n"
                " MAX , P0 , 9223372036854775807 \r\n";
            BankerInput in = importBankerCSV(tmp.write("bom_crlf.csv", csv));
            ValidationResult vr = validateBankerInput(in);
            const bool ok = vr.valid &&
                in.state.available == Vector{9223372036854775807LL} &&
                in.max == Matrix{{9223372036854775807LL}};
            actual = ok ? "PASS" : "FAIL: " + joinErrors(vr.errors);
            return ok;
        });

    runThrowTest(records, "S04", "header with m=0",
        "FAIL import (at least one resource column)",
        "at least one resource column",
        [&]() {
            (void)importBankerCSV(tmp.write("m0.csv", "section,process_id\nAVAILABLE,\n"));
        });

    runThrowTest(records, "S05a", "reject 3a",
        "FAIL import (non-numeric)",
        "Invalid non-negative integer",
        [&]() {
            (void)importBankerCSV(tmp.write("bad_3a.csv",
                "section,process_id,A\nAVAILABLE,,3a\nALLOCATION,P0,0\nMAX,P0,0\n"));
        });

    runThrowTest(records, "S05b", "reject 1.5",
        "FAIL import (decimal)",
        "Invalid non-negative integer",
        [&]() {
            (void)importBankerCSV(tmp.write("bad_dec.csv",
                "section,process_id,A\nAVAILABLE,,1.5\nALLOCATION,P0,0\nMAX,P0,0\n"));
        });

    runThrowTest(records, "S05c", "reject +1",
        "FAIL import (leading plus)",
        "Invalid non-negative integer",
        [&]() {
            (void)importBankerCSV(tmp.write("bad_plus.csv",
                "section,process_id,A\nAVAILABLE,,+1\nALLOCATION,P0,0\nMAX,P0,0\n"));
        });

    runThrowTest(records, "S05d", "reject 1e5",
        "FAIL import (scientific notation)",
        "Invalid non-negative integer",
        [&]() {
            (void)importBankerCSV(tmp.write("bad_sci.csv",
                "section,process_id,A\nAVAILABLE,,1e5\nALLOCATION,P0,0\nMAX,P0,0\n"));
        });

    runThrowTest(records, "S05e", "reject empty resource cell",
        "FAIL import (empty value)",
        "Empty resource value",
        [&]() {
            (void)importBankerCSV(tmp.write("bad_empty.csv",
                "section,process_id,A\nAVAILABLE,,\nALLOCATION,P0,0\nMAX,P0,0\n"));
        });

    runThrowTest(records, "S05f", "reject int64 overflow",
        "FAIL import (overflow)",
        "overflows int64_t",
        [&]() {
            (void)importBankerCSV(tmp.write("bad_ovf.csv",
                "section,process_id,A\nAVAILABLE,,9223372036854775808\nALLOCATION,P0,0\nMAX,P0,0\n"));
        });

    runThrowTest(records, "S06", "duplicate AVAILABLE / non-empty process_id",
        "FAIL import (AVAILABLE process_id must be empty)",
        "AVAILABLE row must have empty process_id",
        [&]() {
            (void)importBankerCSV(tmp.write("bad_avail_id.csv",
                "section,process_id,A\nAVAILABLE,P0,1\nALLOCATION,P0,0\nMAX,P0,0\n"));
        });

    runThrowTest(records, "S07", "MAX process order mismatch vs ALLOCATION",
        "FAIL import (order mismatch)",
        "order/set mismatch",
        [&]() {
            (void)importBankerCSV(tmp.write("bad_order.csv",
                "section,process_id,A\n"
                "AVAILABLE,,1\n"
                "ALLOCATION,P0,0\nALLOCATION,P1,0\n"
                "MAX,P1,1\nMAX,P0,1\n"));
        });

    runThrowTest(records, "S08", "missing REQUEST section in Detection",
        "FAIL import (missing REQUEST)",
        "Missing required REQUEST",
        [&]() {
            (void)importDetectionCSV(tmp.write("missing_req.csv",
                "section,process_id,A\nAVAILABLE,,1\nALLOCATION,P0,0\n"));
        });

    runBoolTest(records, "E01", "exportBankerCSV (safe)",
        "Exact schema 5.1 field,value CSV with safe=true, need_row_*, trace_*",
        [&](std::string& actual) {
            const fs::path outPath = tmp.path / "banker_safe.csv";
            exportBankerCSV(makeSampleBankerSafe(), outPath);
            const std::string content = readFileAll(outPath);
            const std::string expected =
                "field,value\n"
                "safe,true\n"
                "safe_sequence,1;3;4;0;2\n"
                "need_row_count,5\n"
                "need_row_0,7;4;3\n"
                "need_row_1,1;2;2\n"
                "need_row_2,6;0;0\n"
                "need_row_3,0;1;1\n"
                "need_row_4,4;3;1\n"
                "trace_count,5\n"
                "trace_0_process_index,1\n"
                "trace_0_work_before,3;3;2\n"
                "trace_0_work_after,5;3;2\n"
                "trace_0_finish,false;true;false;false;false\n"
                "trace_1_process_index,3\n"
                "trace_1_work_before,5;3;2\n"
                "trace_1_work_after,7;4;3\n"
                "trace_1_finish,false;true;false;true;false\n"
                "trace_2_process_index,4\n"
                "trace_2_work_before,7;4;3\n"
                "trace_2_work_after,7;4;5\n"
                "trace_2_finish,false;true;false;true;true\n"
                "trace_3_process_index,0\n"
                "trace_3_work_before,7;4;5\n"
                "trace_3_work_after,7;5;5\n"
                "trace_3_finish,true;true;false;true;true\n"
                "trace_4_process_index,2\n"
                "trace_4_work_before,7;5;5\n"
                "trace_4_work_after,10;5;7\n"
                "trace_4_finish,true;true;true;true;true\n";
            const bool ok = (content == expected);
            actual = ok ? "PASS (exact match, " + std::to_string(content.size()) + " bytes)"
                        : "FAIL (content mismatch)";
            return ok;
        });

    runBoolTest(records, "E02", "exportBankerCSV (unsafe)",
        "Exact schema 5.1 field,value CSV with safe=false, empty safe_sequence and trace_count=0",
        [&](std::string& actual) {
            const fs::path outPath = tmp.path / "banker_unsafe.csv";
            exportBankerCSV(makeSampleBankerUnsafe(), outPath);
            const std::string content = readFileAll(outPath);
            const std::string expected =
                "field,value\n"
                "safe,false\n"
                "safe_sequence,\n"
                "need_row_count,2\n"
                "need_row_0,2;1\n"
                "need_row_1,2;1\n"
                "trace_count,0\n";
            const bool ok = (content == expected);
            actual = ok ? "PASS (exact match, " + std::to_string(content.size()) + " bytes)"
                        : "FAIL (content mismatch)";
            return ok;
        });

    runBoolTest(records, "E03", "exportDetectionCSV (no deadlock)",
        "Exact schema 5.2 field,value CSV with has_deadlock=false and completion sequence",
        [&](std::string& actual) {
            const fs::path outPath = tmp.path / "detection_no_deadlock.csv";
            exportDetectionCSV(makeSampleDetectionNoDeadlock(), outPath);
            const std::string content = readFileAll(outPath);
            const std::string expected =
                "field,value\n"
                "has_deadlock,false\n"
                "deadlocked_processes,\n"
                "completion_sequence,0;2;3;4;1\n"
                "final_work,7;2;6\n"
                "finish,true;true;true;true;true\n"
                "trace_count,5\n"
                "trace_0_process_index,0\n"
                "trace_0_work_before,0;0;0\n"
                "trace_0_work_after,0;1;0\n"
                "trace_0_finish,true;false;false;false;false\n"
                "trace_1_process_index,2\n"
                "trace_1_work_before,0;1;0\n"
                "trace_1_work_after,3;1;3\n"
                "trace_1_finish,true;false;true;false;false\n"
                "trace_2_process_index,3\n"
                "trace_2_work_before,3;1;3\n"
                "trace_2_work_after,5;2;4\n"
                "trace_2_finish,true;false;true;true;false\n"
                "trace_3_process_index,4\n"
                "trace_3_work_before,5;2;4\n"
                "trace_3_work_after,5;2;6\n"
                "trace_3_finish,true;false;true;true;true\n"
                "trace_4_process_index,1\n"
                "trace_4_work_before,5;2;6\n"
                "trace_4_work_after,7;2;6\n"
                "trace_4_finish,true;true;true;true;true\n";
            const bool ok = (content == expected);
            actual = ok ? "PASS (exact match, " + std::to_string(content.size()) + " bytes)"
                        : "FAIL (content mismatch)";
            return ok;
        });

    runBoolTest(records, "E04", "exportDetectionCSV (deadlock)",
        "Exact schema 5.2 field,value CSV with has_deadlock=true and deadlocked_processes=1;2;3;4",
        [&](std::string& actual) {
            const fs::path outPath = tmp.path / "detection_deadlock.csv";
            exportDetectionCSV(makeSampleDetectionDeadlock(), outPath);
            const std::string content = readFileAll(outPath);
            const std::string expected =
                "field,value\n"
                "has_deadlock,true\n"
                "deadlocked_processes,1;2;3;4\n"
                "completion_sequence,0\n"
                "final_work,0;1;0\n"
                "finish,true;false;false;false;false\n"
                "trace_count,1\n"
                "trace_0_process_index,0\n"
                "trace_0_work_before,0;0;0\n"
                "trace_0_work_after,0;1;0\n"
                "trace_0_finish,true;false;false;false;false\n";
            const bool ok = (content == expected);
            actual = ok ? "PASS (exact match, " + std::to_string(content.size()) + " bytes)"
                        : "FAIL (content mismatch)";
            return ok;
        });

    runBoolTest(records, "E05", "exportRecoveryCSV (success)",
        "Exact schema 5.3 field,value CSV with success=true, state_after_* and detection_after_*",
        [&](std::string& actual) {
            const fs::path outPath = tmp.path / "recovery_success.csv";
            exportRecoveryCSV(makeSampleRecoverySuccess(), outPath);
            const std::string content = readFileAll(outPath);
            const std::string expected =
                "field,value\n"
                "success,true\n"
                "terminated_process_id,P2\n"
                "released_resources,3;0;3\n"
                "state_after_process_ids,P0;P1;P3;P4\n"
                "state_after_resource_ids,A;B;C\n"
                "state_after_available,3;0;3\n"
                "state_after_allocation_row_count,4\n"
                "state_after_allocation_row_0,0;1;0\n"
                "state_after_allocation_row_1,2;0;0\n"
                "state_after_allocation_row_2,2;1;1\n"
                "state_after_allocation_row_3,0;0;2\n"
                "state_after_request_row_count,4\n"
                "state_after_request_row_0,0;0;0\n"
                "state_after_request_row_1,2;0;2\n"
                "state_after_request_row_2,1;0;0\n"
                "state_after_request_row_3,0;0;2\n"
                "detection_after_has_deadlock,false\n"
                "detection_after_deadlocked_processes,\n"
                "detection_after_completion_sequence,0;1;2;3\n"
                "detection_after_final_work,7;2;6\n"
                "detection_after_finish,true;true;true;true\n"
                "detection_after_trace_count,4\n"
                "detection_after_trace_0_process_index,0\n"
                "detection_after_trace_0_work_before,3;0;3\n"
                "detection_after_trace_0_work_after,3;1;3\n"
                "detection_after_trace_0_finish,true;false;false;false\n"
                "detection_after_trace_1_process_index,1\n"
                "detection_after_trace_1_work_before,3;1;3\n"
                "detection_after_trace_1_work_after,5;1;3\n"
                "detection_after_trace_1_finish,true;true;false;false\n"
                "detection_after_trace_2_process_index,2\n"
                "detection_after_trace_2_work_before,5;1;3\n"
                "detection_after_trace_2_work_after,7;2;4\n"
                "detection_after_trace_2_finish,true;true;true;false\n"
                "detection_after_trace_3_process_index,3\n"
                "detection_after_trace_3_work_before,7;2;4\n"
                "detection_after_trace_3_work_after,7;2;6\n"
                "detection_after_trace_3_finish,true;true;true;true\n";
            const bool ok = (content == expected);
            actual = ok ? "PASS (exact match, " + std::to_string(content.size()) + " bytes)"
                        : "FAIL (content mismatch)";
            return ok;
        });

    runBoolTest(records, "E06", "exportRecoveryCSV (failed / empty state)",
        "Exact schema 5.3 field,value CSV with success=false and empty state_after",
        [&](std::string& actual) {
            RecoveryResult res;
            res.success = false;
            res.detectionAfter.hasDeadlock = true;
            res.detectionAfter.deadlockedProcesses = {0};
            res.detectionAfter.finish = {false};

            const fs::path outPath = tmp.path / "recovery_failed.csv";
            exportRecoveryCSV(res, outPath);
            const std::string content = readFileAll(outPath);
            const std::string expected =
                "field,value\n"
                "success,false\n"
                "terminated_process_id,\n"
                "released_resources,\n"
                "state_after_process_ids,\n"
                "state_after_resource_ids,\n"
                "state_after_available,\n"
                "state_after_allocation_row_count,0\n"
                "state_after_request_row_count,0\n"
                "detection_after_has_deadlock,true\n"
                "detection_after_deadlocked_processes,0\n"
                "detection_after_completion_sequence,\n"
                "detection_after_final_work,\n"
                "detection_after_finish,false\n"
                "detection_after_trace_count,0\n";
            const bool ok = (content == expected);
            actual = ok ? "PASS (exact match, " + std::to_string(content.size()) + " bytes)"
                        : "FAIL (content mismatch)";
            return ok;
        });

    runBoolTest(records, "E07", "exportRecoveryCSV (CSV escaping)",
        "Properly quote values containing comma or double quote",
        [&](std::string& actual) {
            RecoveryResult res;
            res.success = true;
            res.terminatedProcessId = "P\"1,A";

            const fs::path outPath = tmp.path / "recovery_escape.csv";
            exportRecoveryCSV(res, outPath);
            const std::string content = readFileAll(outPath);
            const bool ok = contains(content, "terminated_process_id,\"P\"\"1,A\"\n");
            actual = ok ? "PASS (escaped properly)" : "FAIL (escaping mismatch)";
            return ok;
        });

    runThrowTest(records, "E08a", "exportBankerCSV error (empty path)",
        "FAIL export (empty output path)",
        "empty",
        [&]() { exportBankerCSV(makeSampleBankerSafe(), fs::path{}); });

    runThrowTest(records, "E08b", "exportDetectionCSV error (missing parent directory)",
        "FAIL export (parent directory does not exist)",
        "does not exist",
        [&]() {
            exportDetectionCSV(
                makeSampleDetectionDeadlock(),
                tmp.path / "no_such_dir" / "out.csv"
            );
        });

    runThrowTest(records, "E08c", "exportRecoveryCSV error (path is a directory)",
        "FAIL export (path is a directory)",
        "is a directory",
        [&]() { exportRecoveryCSV(makeSampleRecoverySuccess(), tmp.path); });

    runThrowTest(records, "E08d", "exportBankerCSV error (parent path is a file)",
        "FAIL export (parent path is not a directory)",
        "not a directory",
        [&]() {
            const fs::path blocker = tmp.write("blocker.txt", "x");
            exportBankerCSV(makeSampleBankerSafe(), blocker / "out.csv");
        });

    int passCount = 0;
    for (const auto& rec : records) {
        if (rec.passed) ++passCount;
        std::cout << "[" << (rec.passed ? "PASS" : "FAIL") << "] "
                  << rec.id << " | " << rec.name << "\n"
                  << "       Expected: " << rec.expected << "\n"
                  << "       Actual:   " << rec.actual << "\n";
    }

    std::cout << "\n========================================\n"
              << "Result: " << passCount << " / " << records.size() << " passed\n"
              << "========================================\n";

    if (passCount != static_cast<int>(records.size())) {
        return 1;
    }

    if (!sampleOutDir.empty()) {
        try {
            std::error_code ec;
            fs::create_directories(sampleOutDir, ec);
            if (ec) {
                throw std::runtime_error(
                    "Cannot create sample output directory: " + sampleOutDir.string() +
                    " (" + ec.message() + ")"
                );
            }
            exportBankerCSV(makeSampleBankerSafe(), sampleOutDir / "export_banker_safe.csv");
            exportBankerCSV(makeSampleBankerUnsafe(), sampleOutDir / "export_banker_unsafe.csv");
            exportDetectionCSV(
                makeSampleDetectionNoDeadlock(),
                sampleOutDir / "export_detection_no_deadlock.csv"
            );
            exportDetectionCSV(
                makeSampleDetectionDeadlock(),
                sampleOutDir / "export_detection_deadlock.csv"
            );
            exportRecoveryCSV(
                makeSampleRecoverySuccess(),
                sampleOutDir / "export_recovery_success.csv"
            );
            std::cout << "\nSample exported CSV files written to: " << sampleOutDir.string() << "\n";
        } catch (const std::exception& ex) {
            std::cerr << "[FATAL] " << ex.what() << "\n";
            return 1;
        }
    }

    return 0;
}