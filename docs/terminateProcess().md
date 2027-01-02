[Bàn giao luồng Recovery cho GUI – Lương Vũ Phúc Cường]


Tôi đã xem qua `src/gui/main.cpp` (class `Page`), gửi Quân hướng dẫn kết nối `terminateProcess()` bám đúng cấu trúc hiện tại để không phải viết lại thuật toán:

1. Header & biến thành viên cần thêm trong `Page`
- Thêm `#include "../core/recovery.h"` và `#include <QComboBox>`.
- Thêm biến thành viên cho tab `Mode::Recovery`:
  - `QComboBox *victimBox_ = nullptr;` (chọn tiến trình cần hủy)
  - `RecoveryResult recovery_;` và `bool hasRecovery_ = false;` (lưu kết quả để sau này nối `exportRecoveryCSV(recovery_, path)` của Nga)
- Trong lambda `itemChanged` của `table()`, reset thêm `hasRecovery_ = false;`.

2. Giao diện khu vực `actions` khi `mode_ == Mode::Recovery`
- Giữ nút `Chạy` để chạy `detectDeadlock()` trước, đồng thời cập nhật danh sách tiến trình vào `victimBox_` (nạp toàn bộ tiến trình `0..n-1` theo bảng hiện tại, gắn nhãn ` (Deadlock)` cho tiến trình đang kẹt để người dùng dễ nhìn, nhưng vẫn cho chọn tiến trình không deadlock để kiểm thử trường hợp lựa chọn không hợp lệ).
- Gợi ý chọn sẵn (default index trên `victimBox_`): tiến trình deadlock có tổng `allocation[i]` lớn nhất; nếu bằng nhau chọn chỉ số nhỏ nhất.
- Thêm nút `Kết thúc tiến trình` gọi hàm `terminateSelected()`.

3. Luồng xử lý mẫu cho `terminateSelected()` (dùng lại đúng các hàm sẵn có của `Page`)
```cpp
void terminateSelected()
{
    if (mode_ != Mode::Recovery) return;
    output_->clear();
    try {
        const DetectionInput in{readState(), read(second_, "Request")};
        if (!report(validateDetectionInput(in))) return;

        const int row = victimBox_->currentIndex();
        if (row < 0) {
            output_->appendPlainText("Lỗi: Chưa chọn tiến trình để kết thúc.");
            return;
        }
        const auto processIndex = static_cast<std::size_t>(row);

        const DetectionResult initial = detectDeadlock(in);
        const RecoveryResult res = terminateProcess(in, processIndex);

        // Nhánh 1: Lựa chọn không hợp lệ (không đổi bảng, giữ nguyên dữ liệu)
        if (!res.success) {
            if (processIndex >= in.state.allocation.size()) {
                output_->appendPlainText("Lỗi: Chỉ số tiến trình vượt phạm vi.");
            } else if (!initial.hasDeadlock) {
                output_->appendPlainText("Hệ thống không có deadlock, từ chối kết thúc tiến trình.");
            } else {
                output_->appendPlainText(
                    QString("Từ chối hủy: %1 không nằm trong tập tiến trình bị deadlock.")
                        .arg(QString::fromStdString(in.state.processIds[processIndex])));
            }
            return;
        }

        // Nhánh 2 & 3: Hủy hợp lệ -> cập nhật bảng theo stateAfter
        // QUAN TRỌNG: show() kích hoạt itemChanged làm reset hasDetection_,
        // nên phải cập nhật detection_ / recovery_ SAU khi gọi show().
        show(res.stateAfter.state, res.stateAfter.request);
        detection_ = res.detectionAfter;
        hasDetection_ = true;
        recovery_ = res;
        hasRecovery_ = true;
        refreshVictimBox(res.stateAfter.state); // Nạp lại victimBox_ theo processIds MỚI

        output_->appendPlainText(
            QString("Đã kết thúc %1, thu hồi tài nguyên %2.")
                .arg(QString::fromStdString(res.terminatedProcessId),
                     join(res.releasedResources)));
        output_->appendPlainText(
            "Available mới: " + join(res.stateAfter.state.available));

        // QUAN TRỌNG: truyền res.stateAfter.state (KHÔNG truyền in.state cũ)
        // để tránh lệch tên tiến trình sau khi xóa hàng làm dịch chỉ số.
        showDetection(res.stateAfter.state);

        if (res.detectionAfter.hasDeadlock) {
            output_->appendPlainText(
                "Cảnh báo: Hệ thống vẫn còn deadlock. Hãy chọn tiếp một tiến trình deadlock để hủy.");
        } else {
            output_->appendPlainText("Phục hồi hoàn tất: Hệ thống đã hết deadlock.");
        }
    } catch (const std::exception &e) {
        output_->appendPlainText(QString("Lỗi: ") + e.what());
    }
}