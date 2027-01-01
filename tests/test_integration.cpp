#include "csv/csv.h"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace osdlk;

using Indexes = std::vector<std::size_t>;

void checkDetection(const char* path, Indexes expectedDeadlocked,
                    Indexes expectedSequence, Vector expectedWork)
{
    const auto input = importDetectionCSV(path);

    if (!validateDetectionInput(input).valid)
        throw std::runtime_error("Expected valid input");

    const auto result = detectDeadlock(input);

    if (result.hasDeadlock != !expectedDeadlocked.empty() ||
        result.deadlockedProcesses != expectedDeadlocked ||
        result.completionSequence != expectedSequence ||
        result.finalWork != expectedWork ||
        result.trace.size() != expectedSequence.size())
        throw std::runtime_error(
            "Detection result does not match expected");
}

int main()
{
    int passed = 0;
    int total = 0;

    auto run = [&](const char* name, auto test) {
        ++total;
        try {
            test();
            ++passed;
            std::cout << "[PASS] " << name << '\n';
        } catch (const std::exception& e) {
            std::cerr << "[FAIL] " << name
                      << ": " << e.what() << '\n';
        }
    };

    run("INT01 - CSV without deadlock", [] {
        checkDetection(
            "data/detection_valid_no_deadlock.csv",
            {}, {0, 2, 3, 4, 1}, {7, 2, 6});
    });

    run("INT02 - CSV with deadlock", [] {
        checkDetection(
            "data/detection_valid_deadlock.csv",
            {1, 2, 3, 4}, {0}, {0, 1, 0});
    });

    run("INT03 - Zero allocation", [] {
        checkDetection(
            "data/detection_boundary_zero_alloc.csv",
            {1, 2}, {}, {0, 0});
    });

    run("INT04 - Reject invalid CSV before detection", [] {
        bool rejected = false;

        try {
            (void)importDetectionCSV(
                "data/detection_invalid_wrong_section.csv");
        } catch (const std::runtime_error&) {
            rejected = true;
        }

        if (!rejected)
            throw std::runtime_error("Invalid CSV was accepted");
    });

    run("INT05 - CSV Banker safe", [] {
        const auto in = importBankerCSV("data/banker_valid_safe.csv");
        if (!validateBankerInput(in).valid)
            throw std::runtime_error("Expected valid Banker input");

        const auto r = checkSafety(in);
        if (!r.safe || r.safeSequence != Indexes{1, 3, 4, 0, 2} ||
            r.need != Matrix{{7,4,3},{1,2,2},{6,0,0},{0,1,1},{4,3,1}} ||
            r.trace.size() != 5)
            throw std::runtime_error("Incorrect safety result");
    });

    run("INT06 - CSV Banker unsafe", [] {
        const auto in = importBankerCSV("data/banker_valid_unsafe.csv");
        if (!validateBankerInput(in).valid)
            throw std::runtime_error("Expected valid but unsafe input");

        const auto r = checkSafety(in);
        if (r.safe || !r.safeSequence.empty())
            throw std::runtime_error("Unsafe state accepted");
    });

    run("INT07 - CSV Banker invalid allocation", [] {
        const auto in = importBankerCSV("data/banker_invalid_alloc_gt_max.csv");
        if (validateBankerInput(in).valid)
            throw std::runtime_error("Allocation greater than Max accepted");
    });

    run("INT08 - Banker request granted", [] {
        const auto in = importBankerCSV("data/banker_valid_safe.csv");
        if (!validateBankerInput(in).valid)
            throw std::runtime_error("Expected valid input");

        const auto r = requestResources(in, 1, {1, 0, 2});
        if (r.status != RequestStatus::Granted || !r.safety.safe ||
            r.stateAfter.state.available != Vector{2, 3, 0} ||
            r.stateAfter.state.allocation[1] != Vector{3, 0, 2} ||
            in.state.available != Vector{3, 3, 2})
            throw std::runtime_error("Incorrect resource grant");
    });

    run("INT09 - Banker unsafe request rollback", [] {
        const auto in = importBankerCSV("data/banker_valid_safe.csv");
        if (!validateBankerInput(in).valid || !checkSafety(in).safe)
            throw std::runtime_error("Expected valid safe input");

        const auto r = requestResources(in, 4, {3, 3, 0});
        if (r.status != RequestStatus::UnsafeState || r.safety.safe ||
            r.stateAfter.state.available != in.state.available ||
            r.stateAfter.state.allocation != in.state.allocation ||
            r.stateAfter.max != in.max)
            throw std::runtime_error("Unsafe request not rolled back");
    });

    run("INT10 - CSV Detection and Recovery", [] {
        const auto in = importDetectionCSV("data/detection_valid_deadlock.csv");
        if (!validateDetectionInput(in).valid || !detectDeadlock(in).hasDeadlock)
            throw std::runtime_error("Expected deadlock");

        const auto r = terminateProcess(in, 2);
        if (!r.success || r.terminatedProcessId != "P2" ||
            r.releasedResources != Vector{3, 0, 3} ||
            r.stateAfter.state.available != Vector{3, 0, 3} ||
            r.stateAfter.state.processIds !=
                std::vector<std::string>{"P0", "P1", "P3", "P4"} ||
            !validateDetectionInput(r.stateAfter).valid ||
            r.detectionAfter.hasDeadlock ||
            detectDeadlock(r.stateAfter).hasDeadlock)
            throw std::runtime_error("Incorrect recovery result");
    });

    run("INT11 - Reject recovery without deadlock", [] {
        const auto in = importDetectionCSV("data/detection_valid_no_deadlock.csv");
        if (!validateDetectionInput(in).valid || detectDeadlock(in).hasDeadlock)
            throw std::runtime_error("Expected no deadlock");

        const auto r = terminateProcess(in, 0);
        if (r.success || r.stateAfter.state.processIds != in.state.processIds ||
            r.stateAfter.state.available != in.state.available ||
            r.stateAfter.state.allocation != in.state.allocation ||
            r.stateAfter.request != in.request)
            throw std::runtime_error("Invalid recovery changed state");
    });


    run("INT05 - CSV Banker safe", [] {
        const auto in = importBankerCSV("data/banker_valid_safe.csv");
        if (!validateBankerInput(in).valid)
            throw std::runtime_error("Expected valid Banker input");

        const auto r = checkSafety(in);
        if (!r.safe || r.safeSequence != Indexes{1, 3, 4, 0, 2} ||
            r.need != Matrix{{7,4,3},{1,2,2},{6,0,0},{0,1,1},{4,3,1}} ||
            r.trace.size() != 5)
            throw std::runtime_error("Incorrect safety result");
    });

    run("INT06 - CSV Banker unsafe", [] {
        const auto in = importBankerCSV("data/banker_valid_unsafe.csv");
        if (!validateBankerInput(in).valid)
            throw std::runtime_error("Expected valid but unsafe input");

        const auto r = checkSafety(in);
        if (r.safe || !r.safeSequence.empty())
            throw std::runtime_error("Unsafe state accepted");
    });

    run("INT07 - CSV Banker invalid allocation", [] {
        const auto in = importBankerCSV("data/banker_invalid_alloc_gt_max.csv");
        if (validateBankerInput(in).valid)
            throw std::runtime_error("Allocation greater than Max accepted");
    });

    run("INT08 - Banker request granted", [] {
        const auto in = importBankerCSV("data/banker_valid_safe.csv");
        if (!validateBankerInput(in).valid)
            throw std::runtime_error("Expected valid input");

        const auto r = requestResources(in, 1, {1, 0, 2});
        if (r.status != RequestStatus::Granted || !r.safety.safe ||
            r.stateAfter.state.available != Vector{2, 3, 0} ||
            r.stateAfter.state.allocation[1] != Vector{3, 0, 2} ||
            in.state.available != Vector{3, 3, 2})
            throw std::runtime_error("Incorrect resource grant");
    });

    run("INT09 - Banker unsafe request rollback", [] {
        const auto in = importBankerCSV("data/banker_valid_safe.csv");
        if (!validateBankerInput(in).valid || !checkSafety(in).safe)
            throw std::runtime_error("Expected valid safe input");

        const auto r = requestResources(in, 4, {3, 3, 0});
        if (r.status != RequestStatus::UnsafeState || r.safety.safe ||
            r.stateAfter.state.available != in.state.available ||
            r.stateAfter.state.allocation != in.state.allocation ||
            r.stateAfter.max != in.max)
            throw std::runtime_error("Unsafe request not rolled back");
    });

    run("INT10 - CSV Detection and Recovery", [] {
        const auto in = importDetectionCSV("data/detection_valid_deadlock.csv");
        if (!validateDetectionInput(in).valid || !detectDeadlock(in).hasDeadlock)
            throw std::runtime_error("Expected deadlock");

        const auto r = terminateProcess(in, 2);
        if (!r.success || r.terminatedProcessId != "P2" ||
            r.releasedResources != Vector{3, 0, 3} ||
            r.stateAfter.state.available != Vector{3, 0, 3} ||
            r.stateAfter.state.processIds !=
                std::vector<std::string>{"P0", "P1", "P3", "P4"} ||
            !validateDetectionInput(r.stateAfter).valid ||
            r.detectionAfter.hasDeadlock ||
            detectDeadlock(r.stateAfter).hasDeadlock)
            throw std::runtime_error("Incorrect recovery result");
    });

    run("INT11 - Reject recovery without deadlock", [] {
        const auto in = importDetectionCSV("data/detection_valid_no_deadlock.csv");
        if (!validateDetectionInput(in).valid || detectDeadlock(in).hasDeadlock)
            throw std::runtime_error("Expected no deadlock");

        const auto r = terminateProcess(in, 0);
        if (r.success || r.stateAfter.state.processIds != in.state.processIds ||
            r.stateAfter.state.available != in.state.available ||
            r.stateAfter.state.allocation != in.state.allocation ||
            r.stateAfter.request != in.request)
            throw std::runtime_error("Invalid recovery changed state");
    });
    std::cout << passed << "/" << total
              << " integration tests passed\n";

    return passed == total ? 0 : 1;
}
