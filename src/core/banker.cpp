#include "banker.h"

#include <limits>
#include <string>
#include <unordered_set>

namespace osdlk {
namespace {

bool hasUniqueIds(const std::vector<std::string>& ids) {
    return std::unordered_set<std::string>(ids.begin(), ids.end()).size() == ids.size();
}

// Kiểm tra kích thước, ID, giá trị không âm, allocation <= max,
// và tổng available + allocation không tràn kiểu Resource.
bool isValidInput(const BankerInput& input) {
    const ResourceState& state = input.state;
    const std::size_t n = state.allocation.size();
    const std::size_t m = state.available.size();

    if (n == 0 || m == 0 || input.max.size() != n) return false;
    if (state.processIds.size() != n || state.resourceIds.size() != m) return false;
    if (!hasUniqueIds(state.processIds) || !hasUniqueIds(state.resourceIds)) return false;

    for (std::size_t i = 0; i < n; ++i) {
        if (state.allocation[i].size() != m || input.max[i].size() != m) return false;
    }

    for (std::size_t j = 0; j < m; ++j) {
        Resource total = state.available[j];
        if (total < 0) return false;

        for (std::size_t i = 0; i < n; ++i) {
            const Resource held = state.allocation[i][j];
            if (held < 0 || input.max[i][j] < 0 || held > input.max[i][j]) return false;
            if (held > std::numeric_limits<Resource>::max() - total) return false;
            total += held;
        }
    }
    return true;
}

// Chỉ gọi sau khi isValidInput trả về true.
Matrix computeNeed(const BankerInput& input) {
    Matrix need = input.max;
    for (std::size_t i = 0; i < need.size(); ++i) {
        for (std::size_t j = 0; j < need[i].size(); ++j) {
            need[i][j] -= input.state.allocation[i][j];
        }
    }
    return need;
}

// true nếu lhs[j] <= rhs[j] với mọi j (hai vector cùng kích thước).
bool fitsWithin(const Vector& lhs, const Vector& rhs) {
    for (std::size_t j = 0; j < lhs.size(); ++j) {
        if (lhs[j] > rhs[j]) return false;
    }
    return true;
}

} // namespace

SafetyResult checkSafety(const BankerInput& input) {
    SafetyResult result; // safe = false, các danh sách rỗng
    if (!isValidInput(input)) return result;

    const std::size_t n = input.state.allocation.size();
    result.need = computeNeed(input);

    Vector work = input.state.available;
    std::vector<bool> finish(n, false);
    std::vector<std::size_t> sequence;

    bool progressed = true;
    while (progressed) {
        progressed = false;
        for (std::size_t i = 0; i < n; ++i) {
            if (finish[i] || !fitsWithin(result.need[i], work)) continue;

            const Vector workBefore = work;
            for (std::size_t j = 0; j < work.size(); ++j) {
                work[j] += input.state.allocation[i][j];
            }
            finish[i] = true;
            sequence.push_back(i);
            result.trace.push_back(TraceStep{i, workBefore, work, finish});
            progressed = true;
        }
    }

    // Chỉ trả chuỗi khi mọi tiến trình đều hoàn tất.
    result.safe = sequence.size() == n;
    if (result.safe) result.safeSequence = sequence;
    return result;
}

RequestResult requestResources(
    const BankerInput& input,
    std::size_t processIndex,
    const Vector& request
) {
    const auto reject = [&input](RequestStatus status) {
        return RequestResult{status, input, SafetyResult{}};
    };

    if (!isValidInput(input)
        || processIndex >= input.state.allocation.size()
        || request.size() != input.state.available.size()) {
        return reject(RequestStatus::InvalidRequest);
    }
    for (const Resource amount : request) {
        if (amount < 0) return reject(RequestStatus::InvalidRequest);
    }

    const Matrix need = computeNeed(input);
    if (!fitsWithin(request, need[processIndex])) {
        return reject(RequestStatus::ExceedsNeed);
    }
    if (!fitsWithin(request, input.state.available)) {
        return reject(RequestStatus::InsufficientAvailable);
    }

    // Cấp phát thử trên bản sao, input không bị sửa.
    BankerInput trial = input;
    for (std::size_t j = 0; j < request.size(); ++j) {
        trial.state.available[j] -= request[j];
        trial.state.allocation[processIndex][j] += request[j];
    }

    SafetyResult safety = checkSafety(trial);
    if (safety.safe) {
        return RequestResult{RequestStatus::Granted, trial, safety};
    }
    // Hoàn tác: trả lại trạng thái gốc.
    return RequestResult{RequestStatus::UnsafeState, input, safety};
}

} // namespace osdlk