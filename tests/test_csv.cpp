#include "csv/csv.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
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

fs::path findDataDir(int argc, char** argv) {
    std::vector<fs::path> candidates;
    if (argc > 1) {
        candidates.emplace_back(argv[1]);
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

}

int main(int argc, char** argv) {
    std::vector<TestRecord> records;

    fs::path dataDir;
    try {
        dataDir = findDataDir(argc, argv);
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

    return (passCount == static_cast<int>(records.size())) ? 0 : 1;
}