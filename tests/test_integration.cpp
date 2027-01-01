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

    std::cout << passed << "/" << total
              << " integration tests passed\n";

    return passed == total ? 0 : 1;
}
