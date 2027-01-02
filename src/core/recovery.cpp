#include "recovery.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace osdlk {

    // input phải được kiểm tra hợp lệ trước khi gọi (validateDetectionInput).
    RecoveryResult terminateProcess(
        const DetectionInput& input,
        std::size_t processIndex
    ) {
        RecoveryResult result;
        result.stateAfter = input;

        const std::size_t n = input.state.allocation.size();
        const DetectionResult initial = detectDeadlock(input);
        result.detectionAfter = initial;

        // Bước 1: Kiểm tra chỉ số tiến trình hợp lệ
        if (processIndex >= n) {
            return result;
        }

        // Bước 2: Kiểm tra hệ thống có deadlock và tiến trình thuộc tập deadlock
        if (!initial.hasDeadlock) {
            return result;
        }

        const bool isDeadlocked =
            std::find(
                initial.deadlockedProcesses.begin(),
                initial.deadlockedProcesses.end(),
                processIndex
            ) != initial.deadlockedProcesses.end();
        if (!isDeadlocked) {
            return result;
        }

        // Bước 3: Ghi nhận ID tiến trình bị hủy và tài nguyên thu hồi
        if (processIndex < input.state.processIds.size()) {
            result.terminatedProcessId = input.state.processIds[processIndex];
        }
        result.releasedResources = input.state.allocation[processIndex];

        // Bước 4: Cộng tài nguyên của tiến trình bị hủy vào Available
        DetectionInput nextState = input;
        const std::size_t m = std::min(
            nextState.state.available.size(),
            result.releasedResources.size()
        );
        for (std::size_t j = 0; j < m; ++j) {
            nextState.state.available[j] += result.releasedResources[j];
        }

        // Bước 5: Xóa hàng tương ứng khỏi stateAfter (giữ nguyên resourceIds)
        const auto offset = static_cast<std::ptrdiff_t>(processIndex);
        if (processIndex < nextState.state.processIds.size()) {
            nextState.state.processIds.erase(nextState.state.processIds.begin() + offset);
        }
        nextState.state.allocation.erase(nextState.state.allocation.begin() + offset);
        if (processIndex < nextState.request.size()) {
            nextState.request.erase(nextState.request.begin() + offset);
        }

        // Bước 6: Chạy lại Deadlock Detection trên trạng thái mới
        result.stateAfter = std::move(nextState);
        result.detectionAfter = detectDeadlock(result.stateAfter);
        result.success = true;

        return result;
    }

} // namespace osdlk