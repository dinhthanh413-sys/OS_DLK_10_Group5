// 7 test case trong docs/detection.md.
#include "core/detection.h"
#include <iostream>

using namespace osdlk;
using Indexes = std::vector<std::size_t>;

int failed = 0;

void print(const char* label, const Indexes& deadlocked,
           const Indexes& sequence, const Vector& work) {
    std::cout << "  " << label << " deadlock:";
    for (auto i : deadlocked) std::cout << " P" << i;
    std::cout << " | sequence:";
    for (auto i : sequence) std::cout << " P" << i;
    std::cout << " | work:";
    for (auto value : work) std::cout << ' ' << value;
    std::cout << '\n';
}

void test(const char* id, Vector available, Matrix allocation, Matrix request,
          Indexes deadlocked, Indexes sequence, Vector work) {
    const DetectionResult r =
        detectDeadlock({{{}, {}, available, allocation}, request});

    std::vector<bool> finish(allocation.size(), true);
    for (auto i : deadlocked) finish[i] = false;

    bool ok = r.hasDeadlock == !deadlocked.empty()
        && r.deadlockedProcesses == deadlocked
        && r.completionSequence == sequence
        && r.finalWork == work
        && r.finish == finish
        && r.trace.size() == sequence.size();

    // Trace: đúng tiến trình, Work của các bước nối tiếp nhau.
    Vector current = available;
    for (std::size_t k = 0; ok && k < r.trace.size(); ++k) {
        const TraceStep& step = r.trace[k];
        ok = step.processIndex == sequence[k] && step.workBefore == current
            && step.finish[step.processIndex];
        current = step.workAfter;
    }
    ok = ok && current == work;

    if (!ok) ++failed;
    std::cout << id << (ok ? " PASS\n" : " FAIL\n");
    print("Expected", deadlocked, sequence, work);
    print("Actual  ", r.deadlockedProcesses, r.completionSequence, r.finalWork);
}

int main() {
    const Matrix slide = {{0,1,0}, {2,0,0}, {3,0,3}, {2,1,1}, {0,0,2}};

    test("TC1", {0,0}, {{1,0},{0,1}}, {{0,1},{1,0}}, {0,1}, {}, {0,0});
    test("TC2", {0,0}, {{1,0},{0,1}}, {{0,1},{0,0}}, {}, {1,0}, {1,1});
    test("TC3", {0,0,0}, slide, {{0,0,0},{2,0,2},{0,0,0},{1,0,0},{0,0,2}},
         {}, {0,2,3,4,1}, {7,2,6});
    test("TC4", {0,0,0}, slide, {{0,0,0},{2,0,2},{0,0,1},{1,0,0},{0,0,2}},
         {1,2,3,4}, {0}, {0,1,0});
    test("TC5", {0,0}, {{1,0},{0,1},{1,0}}, {{0,1},{1,0},{0,0}},
         {}, {2,1,0}, {2,1});
    test("TC6", {0,0}, {{1,0},{0,1},{0,0}}, {{0,1},{1,0},{1,0}},
         {0,1}, {}, {0,0});
    test("TC7", {2,1}, {{1,0},{0,1}}, {{1,2},{3,0}}, {0,1}, {}, {2,1});

    std::cout << "\nKet qua: " << 7 - failed << "/7 PASS\n";
    return failed == 0 ? 0 : 1;
}
