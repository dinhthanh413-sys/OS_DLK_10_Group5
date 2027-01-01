#include "../src/core/banker.h"

#include <iostream>
#include <limits>
#include <string>

using namespace osdlk;

namespace {

int failures = 0;
int caseFailures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::cout << "    FAIL dong " << __LINE__ << ": " #cond "\n";    \
            ++caseFailures;                                                  \
        }                                                                    \
    } while (false)

void report(const std::string& name) {
    std::cout << (caseFailures == 0 ? "PASS " : "FAIL ") << name << '\n';
    if (caseFailures != 0) ++failures;
    caseFailures = 0;
}

BankerInput make(Vector available, Matrix allocation, Matrix max) {
    BankerInput input;
    for (std::size_t i = 0; i < allocation.size(); ++i) {
        input.state.processIds.push_back("P" + std::to_string(i));
    }
    for (std::size_t j = 0; j < available.size(); ++j) {
        input.state.resourceIds.push_back("R" + std::to_string(j));
    }
    input.state.available = available;
    input.state.allocation = allocation;
    input.max = max;
    return input;
}

bool same(const BankerInput& a, const BankerInput& b) {
    return a.state.processIds == b.state.processIds
        && a.state.resourceIds == b.state.resourceIds
        && a.state.available == b.state.available
        && a.state.allocation == b.state.allocation
        && a.max == b.max;
}

using Seq = std::vector<std::size_t>;

// Ca 4.1
BankerInput safeCase() { return make({0, 0}, {{1, 0}, {0, 1}}, {{1, 1}, {0, 1}}); }

void expectRejected(const BankerInput& input, std::size_t p, const Vector& request,
                    RequestStatus status) {
    const BankerInput original = input;
    const RequestResult r = requestResources(input, p, request);
    CHECK(r.status == status);
    CHECK(same(r.stateAfter, original));
    CHECK(same(input, original));
    CHECK(!r.safety.safe);
    CHECK(r.safety.safeSequence.empty());
    CHECK(r.safety.trace.empty());
}

void testSafe() {
    const SafetyResult r = checkSafety(safeCase());
    CHECK(r.safe);
    CHECK((r.need == Matrix{{0, 1}, {0, 0}}));
    CHECK((r.safeSequence == Seq{1, 0}));
    CHECK(r.trace.size() == 2);
    if (r.trace.size() == 2) {
        CHECK(r.trace[0].processIndex == 1);
        CHECK((r.trace[0].workBefore == Vector{0, 0}));
        CHECK((r.trace[0].workAfter == Vector{0, 1}));
        CHECK((r.trace[0].finish == std::vector<bool>{false, true}));
        CHECK(r.trace[1].processIndex == 0);
        CHECK((r.trace[1].workBefore == Vector{0, 1}));
        CHECK((r.trace[1].workAfter == Vector{1, 1}));
        CHECK((r.trace[1].finish == std::vector<bool>{true, true}));
    }
    report("Safe (4.1)");
}

void testUnsafe() {
    const SafetyResult r = checkSafety(make({0, 1}, {{2, 0}, {1, 1}}, {{3, 2}, {2, 2}}));
    CHECK(!r.safe);
    CHECK((r.need == Matrix{{1, 2}, {1, 1}}));
    CHECK(r.safeSequence.empty());
    CHECK(r.trace.empty());
    report("Unsafe (4.2)");
}

void testPartialProgress() {
    // P0 chay duoc, P1 thi khong: giu trace, khong tra chuoi an toan.
    const SafetyResult r = checkSafety(make({1}, {{1}, {1}}, {{2}, {5}}));
    CHECK(!r.safe);
    CHECK(r.safeSequence.empty());
    CHECK(r.trace.size() == 1);
    report("Unsafe co tien trinh hoan tat mot phan");
}

void testGranted() {
    const BankerInput input = make({1, 1}, {{1, 0}, {0, 1}}, {{2, 1}, {1, 2}});
    const BankerInput original = input;
    const RequestResult r = requestResources(input, 0, {1, 0});
    CHECK(r.status == RequestStatus::Granted);
    CHECK((r.stateAfter.state.available == Vector{0, 1}));
    CHECK((r.stateAfter.state.allocation == Matrix{{2, 0}, {0, 1}}));
    CHECK(r.safety.safe);
    CHECK((r.safety.safeSequence == Seq{0, 1}));
    CHECK(same(input, original));
    report("Granted (4.3)");
}

void testUnsafeStateSpec() {
    const BankerInput input = make({1, 0}, {{0, 0}, {1, 0}}, {{1, 1}, {2, 1}});
    const RequestResult r = requestResources(input, 1, {1, 0});
    CHECK(r.status == RequestStatus::UnsafeState);
    CHECK(same(r.stateAfter, input));
    CHECK(!r.safety.safe);
    CHECK(r.safety.safeSequence.empty());
    report("UnsafeState (4.3)");
}

void testUnsafeStateFromSafe() {
    // Trang thai goc an toan, chinh request lam no mat an toan.
    const BankerInput input = make({2}, {{1}, {1}}, {{4}, {3}});
    CHECK(checkSafety(input).safe);
    const BankerInput original = input;
    const RequestResult r = requestResources(input, 0, {1});
    CHECK(r.status == RequestStatus::UnsafeState);
    CHECK(same(r.stateAfter, original));
    CHECK(same(input, original));
    CHECK(!r.safety.safe);
    CHECK((r.safety.need == Matrix{{2}, {2}}));
    CHECK(r.safety.safeSequence.empty());
    report("UnsafeState tu trang thai dang safe (hoan tac)");
}

void testExceedsNeed() {
    expectRejected(safeCase(), 1, {0, 1}, RequestStatus::ExceedsNeed);
    report("ExceedsNeed (4.3)");
}

void testInsufficient() {
    expectRejected(safeCase(), 0, {0, 1}, RequestStatus::InsufficientAvailable);
    report("InsufficientAvailable (4.3)");
}

void testInvalidRequest() {
    expectRejected(safeCase(), 5, {0, 0}, RequestStatus::InvalidRequest);
    expectRejected(safeCase(), 2, {0, 0}, RequestStatus::InvalidRequest);
    expectRejected(safeCase(), 0, {0}, RequestStatus::InvalidRequest);
    expectRejected(safeCase(), 0, {0, 0, 0}, RequestStatus::InvalidRequest);
    expectRejected(safeCase(), 0, {0, -1}, RequestStatus::InvalidRequest);
    report("InvalidRequest (4.3)");
}

void testInvalidInput() {
    const Resource big = std::numeric_limits<Resource>::max();
    std::vector<BankerInput> bad = {
        BankerInput{},
        make({}, {{}}, {{}}),
        make({1}, {{1}}, {}),
        make({1, 1}, {{1}}, {{1, 1}}),
        make({1, 1}, {{1, 1}}, {{1}}),
        make({-1}, {{0}}, {{1}}),
        make({1}, {{-1}}, {{1}}),
        make({1}, {{0}}, {{-1}}),
        make({1}, {{2}}, {{1}}),
        make({big}, {{1}}, {{1}}),
    };
    BankerInput dupProcess = safeCase();
    dupProcess.state.processIds = {"P0", "P0"};
    BankerInput dupResource = safeCase();
    dupResource.state.resourceIds = {"R0", "R0"};
    BankerInput missingId = safeCase();
    missingId.state.processIds.pop_back();
    bad.push_back(dupProcess);
    bad.push_back(dupResource);
    bad.push_back(missingId);

    for (const BankerInput& input : bad) {
        const SafetyResult s = checkSafety(input);
        CHECK(!s.safe);
        CHECK(s.need.empty());
        CHECK(s.safeSequence.empty());
        CHECK(s.trace.empty());
        const RequestResult r = requestResources(input, 0, {0});
        CHECK(r.status == RequestStatus::InvalidRequest);
        CHECK(same(r.stateAfter, input));
    }
    report("Input khong hop le");
}

} // namespace

int main() {
    testSafe();
    testUnsafe();
    testPartialProgress();
    testGranted();
    testUnsafeStateSpec();
    testUnsafeStateFromSafe();
    testExceedsNeed();
    testInsufficient();
    testInvalidRequest();
    testInvalidInput();
    std::cout << (failures == 0 ? "TAT CA TEST PASS" : "CO TEST FAIL") << '\n';
    return failures == 0 ? 0 : 1;
}