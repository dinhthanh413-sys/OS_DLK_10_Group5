#include "detection.h"

namespace osdlk {

// input phải được kiểm tra bằng validateDetectionInput trước khi gọi.
DetectionResult detectDeadlock(const DetectionInput& input) {
    const Matrix& allocation = input.state.allocation;
    const std::size_t n = allocation.size();
    const std::size_t m = input.state.available.size();

    DetectionResult result;
    Vector work = input.state.available;

    // Tiến trình không giữ tài nguyên nào thì Finish = true.
    for (std::size_t i = 0; i < n; ++i) {
        result.finish.push_back(allocation[i] == Vector(m, 0));
    }

    // Lặp đến khi cả một lượt không chọn được tiến trình nào.
    bool progressed = true;
    while (progressed) {
        progressed = false;
        for (std::size_t i = 0; i < n; ++i) {
            if (result.finish[i]) continue;

            bool enough = true;  // Request[i] <= Work với mọi loại
            for (std::size_t j = 0; j < m; ++j) {
                if (input.request[i][j] > work[j]) enough = false;
            }
            if (!enough) continue;

            // Pi chạy xong và trả lại tài nguyên.
            const Vector before = work;
            for (std::size_t j = 0; j < m; ++j) {
                work[j] += allocation[i][j];
            }
            result.finish[i] = true;
            result.completionSequence.push_back(i);
            result.trace.push_back({i, before, work, result.finish});
            progressed = true;
        }
    }

    for (std::size_t i = 0; i < n; ++i) {
        if (!result.finish[i]) result.deadlockedProcesses.push_back(i);
    }
    result.hasDeadlock = !result.deadlockedProcesses.empty();
    result.finalWork = work;
    return result;
}

} // namespace osdlk
