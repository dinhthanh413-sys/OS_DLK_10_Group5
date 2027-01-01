// 8 test case trong docs/recovery.md.
#include "core/recovery.h"

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

using namespace osdlk;
using Indexes = std::vector<std::size_t>;
using Strings = std::vector<std::string>;

int failed = 0;

struct ExpectedRecovery {
    bool success;
    std::string terminatedProcessId;
    Vector releasedResources;
    Strings processIdsAfter;
    Vector availableAfter;
    bool hasDeadlockAfter;
    Indexes deadlockedAfter;
    Indexes sequenceAfter;
    Vector finalWorkAfter;
};

DetectionInput makeInput(
    Strings processIds,
    Strings resourceIds,
    Vector available,
    Matrix allocation,
    Matrix request
) {
    DetectionInput input;
    input.state.processIds = std::move(processIds);
    input.state.resourceIds = std::move(resourceIds);
    input.state.available = std::move(available);
    input.state.allocation = std::move(allocation);
    input.request = std::move(request);
    return input;
}

void printVector(const Vector& vec) {
    std::cout << '[';
    for (std::size_t i = 0; i < vec.size(); ++i) {
        if (i > 0) std::cout << ',';
        std::cout << vec[i];
    }
    std::cout << ']';
}

void printProcesses(const Indexes& indexes, const Strings& processIds) {
    if (indexes.empty()) {
        std::cout << "none";
        return;
    }
    for (std::size_t k = 0; k < indexes.size(); ++k) {
        if (k > 0) std::cout << ' ';
        const std::size_t idx = indexes[k];
        if (idx < processIds.size()) {
            std::cout << processIds[idx];
        }
        else {
            std::cout << 'P' << idx;
        }
    }
}

void printSummary(
    const char* label,
    bool success,
    const std::string& terminatedId,
    const Vector& released,
    const Strings& processIdsAfter,
    const Vector& availableAfter,
    bool hasDeadlock,
    const Indexes& deadlocked,
    const Indexes& sequence,
    const Vector& finalWork
) {
    std::cout << "  " << label
        << " success=" << (success ? "true" : "false")
        << " | terminated=" << (terminatedId.empty() ? "-" : terminatedId)
        << " | released=";
    printVector(released);
    std::cout << " | availAfter=";
    printVector(availableAfter);
    std::cout << " | deadlock=" << (hasDeadlock ? "true" : "false") << " (";
    printProcesses(deadlocked, processIdsAfter);
    std::cout << ") | seq=";
    printProcesses(sequence, processIdsAfter);
    std::cout << " | finalWork=";
    printVector(finalWork);
    std::cout << '\n';
}

void test(
    const char* id,
    const DetectionInput& input,
    std::size_t processIndex,
    const ExpectedRecovery& exp
) {
    const RecoveryResult r = terminateProcess(input, processIndex);

    Matrix expectedAllocation = input.state.allocation;
    Matrix expectedRequest = input.request;
    if (exp.success && processIndex < expectedAllocation.size()) {
        const auto offset = static_cast<std::ptrdiff_t>(processIndex);
        expectedAllocation.erase(expectedAllocation.begin() + offset);
        expectedRequest.erase(expectedRequest.begin() + offset);
    }

    const bool ok =
        r.success == exp.success &&
        r.terminatedProcessId == exp.terminatedProcessId &&
        r.releasedResources == exp.releasedResources &&
        r.stateAfter.state.processIds == exp.processIdsAfter &&
        r.stateAfter.state.resourceIds == input.state.resourceIds &&
        r.stateAfter.state.available == exp.availableAfter &&
        r.stateAfter.state.allocation == expectedAllocation &&
        r.stateAfter.request == expectedRequest &&
        r.detectionAfter.hasDeadlock == exp.hasDeadlockAfter &&
        r.detectionAfter.deadlockedProcesses == exp.deadlockedAfter &&
        r.detectionAfter.completionSequence == exp.sequenceAfter &&
        r.detectionAfter.finalWork == exp.finalWorkAfter &&
        r.detectionAfter.trace.size() == exp.sequenceAfter.size();

    if (!ok) ++failed;
    std::cout << id << (ok ? " PASS\n" : " FAIL\n");
    printSummary(
        "Expected",
        exp.success,
        exp.terminatedProcessId,
        exp.releasedResources,
        exp.processIdsAfter,
        exp.availableAfter,
        exp.hasDeadlockAfter,
        exp.deadlockedAfter,
        exp.sequenceAfter,
        exp.finalWorkAfter
    );
    printSummary(
        "Actual  ",
        r.success,
        r.terminatedProcessId,
        r.releasedResources,
        r.stateAfter.state.processIds,
        r.stateAfter.state.available,
        r.detectionAfter.hasDeadlock,
        r.detectionAfter.deadlockedProcesses,
        r.detectionAfter.completionSequence,
        r.detectionAfter.finalWork
    );
}

int main() {
    const DetectionInput basicDeadlock = makeInput(
        { "P0", "P1" },
        { "R0", "R1" },
        { 0, 0 },
        { { 1, 0 },{ 0, 1 } },
        { { 0, 1 },{ 1, 0 } }
    );

    const DetectionInput slideDeadlock = makeInput(
        { "P0", "P1", "P2", "P3", "P4" },
        { "A", "B", "C" },
        { 0, 0, 0 },
        { { 0, 1, 0 },{ 2, 0, 0 },{ 3, 0, 3 },{ 2, 1, 1 },{ 0, 0, 2 } },
        { { 0, 0, 0 },{ 2, 0, 2 },{ 0, 0, 1 },{ 1, 0, 0 },{ 0, 0, 2 } }
    );

    const DetectionInput partialRecovery = makeInput(
        { "P0", "P1", "P2" },
        { "R0", "R1" },
        { 0, 0 },
        { { 2, 0 },{ 0, 1 },{ 1, 0 } },
        { { 0, 1 },{ 2, 0 },{ 0, 1 } }
    );

    const DetectionInput noDeadlock = makeInput(
        { "P0", "P1" },
        { "R0", "R1" },
        { 0, 0 },
        { { 1, 0 },{ 0, 1 } },
        { { 0, 1 },{ 0, 0 } }
    );

    const DetectionInput zeroAllocProcess = makeInput(
        { "P0", "P1", "P2" },
        { "R0", "R1" },
        { 0, 0 },
        { { 1, 0 },{ 0, 1 },{ 0, 0 } },
        { { 0, 1 },{ 1, 0 },{ 1, 0 } }
    );

    // TC1: Hủy P0 trong ca deadlock cơ bản -> hết deadlock
    test("TC1", basicDeadlock, 0, {
        true, "P0",{ 1, 0 },{ "P1" },{ 1, 0 }, false,{},{ 0 },{ 1, 1 }
        });

    // TC2: Hủy P1 trong ca deadlock cơ bản -> hết deadlock
    test("TC2", basicDeadlock, 1, {
        true, "P1",{ 0, 1 },{ "P0" },{ 0, 1 }, false,{},{ 0 },{ 1, 1 }
        });

    // TC3: Ca slide (TC4 của detection.md), hủy P2 -> hết deadlock
    test("TC3", slideDeadlock, 2, {
        true, "P2",{ 3, 0, 3 },{ "P0", "P1", "P3", "P4" },{ 3, 0, 3 },
        false,{},{ 0, 1, 2, 3 },{ 7, 2, 6 }
        });

    // TC4: Hủy P2 nhưng giải phóng chưa đủ tài nguyên -> vẫn còn deadlock
    test("TC4", partialRecovery, 2, {
        true, "P2",{ 1, 0 },{ "P0", "P1" },{ 1, 0 }, true,{ 0, 1 },{},{ 1, 0 }
        });

    // TC5: Chọn nhầm P0 không bị deadlock -> từ chối hủy
    test("TC5", slideDeadlock, 0, {
        false, "",{},{ "P0", "P1", "P2", "P3", "P4" },{ 0, 0, 0 },
        true,{ 1, 2, 3, 4 },{ 0 },{ 0, 1, 0 }
        });

    // TC6: Hệ thống không có deadlock -> từ chối hủy
    test("TC6", noDeadlock, 0, {
        false, "",{},{ "P0", "P1" },{ 0, 0 }, false,{},{ 1, 0 },{ 1, 1 }
        });

    // TC7: processIndex vượt ngoài phạm vi -> từ chối hủy
    test("TC7", basicDeadlock, 5, {
        false, "",{},{ "P0", "P1" },{ 0, 0 }, true,{ 0, 1 },{},{ 0, 0 }
        });

    // TC8: Chọn P2 không giữ tài nguyên (Finish=true từ đầu) -> từ chối hủy
    test("TC8", zeroAllocProcess, 2, {
        false, "",{},{ "P0", "P1", "P2" },{ 0, 0 }, true,{ 0, 1 },{},{ 0, 0 }
        });

    std::cout << "\nKet qua: " << 8 - failed << "/8 PASS\n";
    return failed == 0 ? 0 : 1;
}