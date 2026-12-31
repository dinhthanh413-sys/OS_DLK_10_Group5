Thiết kế module Recovery

Người thực hiện: Lương Vũ Phúc Cường · Branch: `feature/recovery`

## 1. Recovery làm gì?

Mô phỏng cơ chế hồi phục sau deadlock bằng cách **hủy một tiến trình đang bị deadlock (`terminateProcess`)**: thu hồi toàn bộ tài nguyên tiến trình đó đang giữ cộng vào `Available`, xóa hàng tương ứng khỏi trạng thái hệ thống, sau đó chạy lại `detectDeadlock` để kiểm tra xem hệ thống còn deadlock hay không.

## 2. Đầu vào và đầu ra

Hàm: `RecoveryResult terminateProcess(const DetectionInput& input, std::size_t processIndex);`

Khai báo tại `src/core/recovery.h` (namespace `osdlk`), sử dụng kiểu dữ liệu từ `src/core/types.h` và `src/core/detection.h`.

| Đầu vào | Kiểu dữ liệu | Ý nghĩa |
| :--- | :--- | :--- |
| `input` | `const DetectionInput&` | Trạng thái hệ thống hiện tại trước khi hủy |
| `input.state.processIds` | `std::vector<std::string>` | Danh sách ID tiến trình (ví dụ `"P0"`, `"P1"`) |
| `input.state.resourceIds` | `std::vector<std::string>` | Danh sách ID loại tài nguyên (ví dụ `"R0"`, `"R1"`) |
| `input.state.available` | `Vector` | Số tài nguyên đang rảnh |
| `input.state.allocation` | `Matrix` | Ma trận tài nguyên mỗi tiến trình đang giữ |
| `input.request` | `Matrix` | Ma trận tài nguyên mỗi tiến trình đang yêu cầu thêm |
| `processIndex` | `std::size_t` | Chỉ số (bắt đầu từ 0) của tiến trình được chọn để hủy |

| Đầu ra (`RecoveryResult`) | Kiểu dữ liệu | Ý nghĩa |
| :--- | :--- | :--- |
| `success` | `bool` | `true` nếu hủy hợp lệ thành công; `false` nếu từ chối hủy (chọn sai chỉ số, không có deadlock, hoặc tiến trình không bị deadlock) |
| `terminatedProcessId` | `std::string` | ID của tiến trình đã bị hủy (rỗng `""` nếu `success = false`) |
| `releasedResources` | `Vector` | Số tài nguyên đã thu hồi từ tiến trình bị hủy (rỗng nếu `success = false`) |
| `stateAfter` | `DetectionInput` | Trạng thái mới sau khi thu hồi và xóa hàng tiến trình (giữ nguyên `input` nếu `success = false`) |
| `detectionAfter` | `DetectionResult` | Kết quả gọi lại `detectDeadlock(stateAfter)` (hoặc kết quả detection ban đầu nếu `success = false`) |

*Ghi chú:*
- Dữ liệu `input` phải được kiểm tra hợp lệ trước khi gọi hàm (ví dụ `validateDetectionInput` như nêu trong `docs/detection.md`).
- `success = true` nghĩa là **thao tác hủy hợp lệ đã được thực hiện**; muốn biết hệ thống đã thoát hẳn deadlock hay chưa thì kiểm tra `detectionAfter.hasDeadlock == false`.

## 3. Quy tắc chọn tiến trình để hủy (Victim Selection)

Hàm `terminateProcess` nhận trực tiếp `processIndex` (do người dùng chọn trên giao diện hoặc do tầng điều khiển gợi ý). Khi chọn tiến trình để hủy cần tuân theo:

1. **Điều kiện bắt buộc:**
   - `processIndex` phải nằm trong phạm vi `0 <= processIndex < n` (với `n` là số tiến trình).
   - Hệ thống phải đang có deadlock (`initial.hasDeadlock == true`).
   - `processIndex` phải thuộc `initial.deadlockedProcesses`.
2. **Quy tắc ưu tiên khi hệ thống gợi ý tiến trình (để hạn chế hủy nhiều lần):**
   - **Ưu tiên 1 – Giải phóng tài nguyên hiệu quả nhất:** Chọn tiến trình deadlock đang giữ tổng lượng tài nguyên lớn nhất (`sum(allocation[i])`) hoặc đang giữ loại tài nguyên mà nhiều tiến trình deadlock khác đang chờ, nhằm tăng khả năng thoát deadlock chỉ sau 1 lần hủy.
   - **Ưu tiên 2 – Phá hòa (Tie-breaker):** Nếu nhiều tiến trình có lượng tài nguyên tương đương nhau (như `P0` và `P1` ở ví dụ mục 5.1), chọn tiến trình có `processIndex` nhỏ nhất để kết quả nhất quán và dễ kiểm thử.
   - *(Mở rộng tương lai nếu cần)*: Có thể bổ sung tiêu chí độ ưu tiên, thời gian đã thực thi hoặc chi phí khởi động lại tiến trình; hiện chưa thêm vào `types.h` để giữ nguyên interface dùng chung.

### Các trường hợp chọn sai
- **Chọn `processIndex` ngoài phạm vi (`>= n`):** Tránh truy cập vượt mảng; từ chối hủy và trả `success = false`.
- **Chọn tiến trình khi hệ thống không có deadlock:** Không có lý do hủy; từ chối hủy và trả `success = false`.
- **Chọn tiến trình không thuộc tập deadlock** (ví dụ tiến trình đang hoàn tất bình thường hoặc tiến trình không giữ tài nguyên có `Finish = true` từ đầu): Tránh hủy oan mà deadlock vẫn còn; từ chối hủy và trả `success = false`.
- **Chọn đúng tiến trình deadlock nhưng giải phóng chưa đủ tài nguyên:** Thao tác hủy vẫn hợp lệ (`success = true`), nhưng `detectionAfter.hasDeadlock` vẫn là `true` → cần thực hiện Recovery thêm bước nữa.

## 4. Pseudocode

```text
FUNCTION terminateProcess(input, processIndex):
    result.success ← false
    result.terminatedProcessId ← ""
    result.releasedResources ← rỗng
    result.stateAfter ← bản sao của input

    n ← độ dài của input.state.processIds
    m ← độ dài của input.state.available

    // Bước 1: Kiểm tra chỉ số tiến trình hợp lệ
    IF processIndex >= n:
        result.detectionAfter ← detectDeadlock(input)
        RETURN result

    // Bước 2: Chạy Detection để xác định tập tiến trình đang deadlock
    initial ← detectDeadlock(input)
    result.detectionAfter ← initial

    IF initial.hasDeadlock = false:
        RETURN result

    IF processIndex KHÔNG NẰM TRONG initial.deadlockedProcesses:
        RETURN result

    // Bước 3: Ghi nhận thông tin tiến trình bị hủy và tài nguyên thu hồi
    result.terminatedProcessId ← input.state.processIds[processIndex]
    result.releasedResources ← input.state.allocation[processIndex]

    // Bước 4: Cộng tài nguyên của tiến trình bị hủy vào Available
    stateAfter ← bản sao của input
    FOR j ← 0 TO m - 1:
        stateAfter.state.available[j] ← stateAfter.state.available[j] + result.releasedResources[j]

    // Bước 5: Xóa hàng tương ứng khỏi stateAfter (giữ nguyên resourceIds)
    REMOVE phần tử tại vị trí processIndex KHỎI stateAfter.state.processIds
    REMOVE hàng tại vị trí processIndex KHỎI stateAfter.state.allocation
    REMOVE hàng tại vị trí processIndex KHỎI stateAfter.request

    // Bước 6: Chạy lại Deadlock Detection trên trạng thái mới
    result.stateAfter ← stateAfter
    result.detectionAfter ← detectDeadlock(stateAfter)
    result.success ← true

    RETURN result
```

## 5. Ví dụ tính tay (trạng thái trước và sau)

### 5.1. Ca chuẩn – Dữ liệu mục 3.2 (TC1 của `detection.md`), hủy `P0`

Có 2 loại tài nguyên `(R0, R1)`. `Available = (0, 0)`.

**Trạng thái trước Recovery (`input`):**

| Tiến trình | Chỉ số | Allocation | Request |
| :--- | :---: | :---: | :---: |
| `P0` | 0 | (1, 0) | (0, 1) |
| `P1` | 1 | (0, 1) | (1, 0) |

- Kết quả `detectDeadlock(input)`: `hasDeadlock = true`, `deadlockedProcesses = [0, 1]` (`P0`, `P1`).

**Thực hiện `terminateProcess(input, 0)` (hủy `P0`):**
1. Kiểm tra `processIndex = 0 < 2`, `initial.hasDeadlock = true`, và `0 ∈ [0, 1]` → Hợp lệ.
2. `terminatedProcessId = "P0"`, `releasedResources = (1, 0)`.
3. Cập nhật `Available`: `(0, 0) + (1, 0) = (1, 0)`.
4. Xóa hàng `0` (`P0`) khỏi `processIds`, `allocation`, `request`.

**Trạng thái sau Recovery (`stateAfter`):**

`Available = (1, 0)`. `processIds = ["P1"]` (chỉ số mới của `P1` là `0`).

| Tiến trình | Chỉ số mới | Allocation | Request |
| :--- | :---: | :---: | :---: |
| `P1` | 0 | (0, 1) | (1, 0) |

**Chạy lại `detectDeadlock(stateAfter)`:**

| Bước | Xét | Request | Work | Đủ không? | Work mới | Finish `[P1]` |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| 1 | `P1` | (1, 0) | (1, 0) | Có | (1, 1) | `[true]` |

**Kết quả trả về:** `success = true`, `terminatedProcessId = "P0"`, `releasedResources = (1, 0)`, `detectionAfter.hasDeadlock = false`, `detectionAfter.deadlockedProcesses = []`, `detectionAfter.completionSequence = [0]` (tương ứng `P1`), `detectionAfter.finalWork = (1, 1)`. Hệ thống **không còn deadlock**.

### 5.2. Chọn tiến trình deadlock nhưng chưa đủ tài nguyên (hủy 1 lần vẫn còn deadlock)

Có 2 loại tài nguyên `(R0, R1)`. `Available = (0, 0)`.

| Tiến trình | Chỉ số | Allocation | Request |
| :--- | :---: | :---: | :---: |
| `P0` | 0 | (2, 0) | (0, 1) |
| `P1` | 1 | (0, 1) | (2, 0) |
| `P2` | 2 | (1, 0) | (0, 1) |

- Ban đầu: `deadlockedProcesses = [0, 1, 2]` (`P0, P1, P2`).
- Nếu gọi `terminateProcess(input, 2)` (hủy `P2` – chỉ giữ `(1, 0)`):
  - `Available` mới = `(0, 0) + (1, 0) = (1, 0)`.
  - `stateAfter` còn `P0` (cần `(0, 1)`) và `P1` (cần `(2, 0)`).
  - Bảng chạy lại Detection:

| Bước | Xét | Request | Work | Đủ không? | Work mới | Finish `[P0, P1]` |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| 1 | `P0` | (0, 1) | (1, 0) | Không | (1, 0) | `[false, false]` |
| 2 | `P1` | (2, 0) | (1, 0) | Không | (1, 0) | `[false, false]` |

  - Kết quả: `success = true` (hủy hợp lệ), nhưng `detectionAfter.hasDeadlock = true`, `deadlockedProcesses = [0, 1]` (`P0, P1` vẫn deadlock).
- Ngược lại, theo quy tắc ưu tiên chọn tiến trình giữ nhiều tài nguyên nhất (`P0`, `processIndex = 0`):
  - `Available` mới = `(2, 0)` → `P1` hoàn tất (`Work = (2, 1)`) → `P2` hoàn tất (`Work = (3, 1)`).
  - Kết quả: `detectionAfter.hasDeadlock = false` ngay sau 1 bước.

### 5.3. Chọn tiến trình không bị deadlock (dùng TC4 của `detection.md`)

Có 3 loại tài nguyên `(A, B, C)`. `Available = (0, 0, 0)`.

| Tiến trình | Chỉ số | Allocation | Request |
| :--- | :---: | :---: | :---: |
| `P0` | 0 | (0, 1, 0) | (0, 0, 0) |
| `P1` | 1 | (2, 0, 0) | (2, 0, 2) |
| `P2` | 2 | (3, 0, 3) | (0, 0, 1) |
| `P3` | 3 | (2, 1, 1) | (1, 0, 0) |
| `P4` | 4 | (0, 0, 2) | (0, 0, 2) |

- Ban đầu: `P0` hoàn tất được ngay, nên `deadlockedProcesses = [1, 2, 3, 4]` (`P1, P2, P3, P4`).
- Nếu gọi `terminateProcess(input, 0)` (chọn nhầm `P0` không bị deadlock):
  - Từ chối hủy → `success = false`, `terminatedProcessId = ""`, `releasedResources = []`, `stateAfter` giữ nguyên cả 5 tiến trình, `detectionAfter` giữ nguyên `deadlockedProcesses = [1, 2, 3, 4]`.
- Nếu gọi `terminateProcess(input, 2)` (chọn `P2` giữ nhiều tài nguyên nhất `(3, 0, 3)`):
  - `Available` mới = `(3, 0, 3)`; `stateAfter` còn `["P0", "P1", "P3", "P4"]`.
  - Bảng chạy lại Detection:

| Bước | Xét | Request | Work | Đủ không? | Work mới | Finish `[P0, P1, P3, P4]` |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| 1 | `P0` | (0, 0, 0) | (3, 0, 3) | Có | (3, 1, 3) | `[true, false, false, false]` |
| 2 | `P1` | (2, 0, 2) | (3, 1, 3) | Có | (5, 1, 3) | `[true, true, false, false]` |
| 3 | `P3` | (1, 0, 0) | (5, 1, 3) | Có | (7, 2, 4) | `[true, true, true, false]` |
| 4 | `P4` | (0, 0, 2) | (7, 2, 4) | Có | (7, 2, 6) | `[true, true, true, true]` |

  - Kết quả: `success = true`, `detectionAfter.hasDeadlock = false`, `completionSequence = [0, 1, 2, 3]` (tương ứng `P0, P1, P3, P4`), `finalWork = (7, 2, 6)`.

## 6. Test case

*(Ghi chú: Thiết kế ngày 31/12 chưa chạy code C++ nên chưa ghi cột `Actual Result`.)*

| Mã | Loại | Dữ liệu vào (`Available`; `Allocation`; `Request`) | `processIndex` | Kết quả mong đợi (`Expected Result`) | Lý do |
| :--- | :--- | :--- | :---: | :--- | :--- |
| **TC1** | Thường | `Avail=(0,0)`; `P0:(1,0)/(0,1)`; `P1:(0,1)/(1,0)` *(TC1 của `detection.md`)* | `0` (`P0`) | `success=true`, hủy `"P0"`, trả `(1,0)`; `Avail` mới `(1,0)`; còn `["P1"]`; `hasDeadlock=false`, `finalWork=(1,1)` | Tài nguyên `P0` trả lại đủ đáp ứng `Request=(1,0)` của `P1` |
| **TC2** | Thường | Giống TC1 | `1` (`P1`) | `success=true`, hủy `"P1"`, trả `(0,1)`; `Avail` mới `(0,1)`; còn `["P0"]`; `hasDeadlock=false`, `finalWork=(1,1)` | Tài nguyên `P1` trả lại đủ đáp ứng `Request=(0,1)` của `P0` |
| **TC3** | Slide | `Avail=(0,0,0)`; 5 tiến trình `P0..P4` như mục 5.3 *(TC4 của `detection.md`)* | `2` (`P2`) | `success=true`, hủy `"P2"`, trả `(3,0,3)`; `Avail` mới `(3,0,3)`; còn `P0,P1,P3,P4`; `hasDeadlock=false`, thứ tự `P0, P1, P3, P4`, `finalWork=(7,2,6)` | Giải phóng `P2` cấp đủ tài nguyên `A` và `C` cho các tiến trình còn lại hoàn tất |
| **TC4** | Dễ sai | `Avail=(0,0)`; `P0:(2,0)/(0,1)`; `P1:(0,1)/(2,0)`; `P2:(1,0)/(0,1)` | `2` (`P2`) | `success=true`, hủy `"P2"`, trả `(1,0)`; `Avail` mới `(1,0)`; còn `["P0","P1"]`; `hasDeadlock=true`, `deadlockedProcesses=[0,1]` | `P2` trả `1` đơn vị `R0`, chưa đủ cho `P1` `(2,0)` và không có `R1` cho `P0` |
| **TC5** | Dễ sai | Giống TC3 *(TC4 của `detection.md`)* | `0` (`P0`) | `success=false`, `terminatedProcessId=""`, `releasedResources=[]`; `stateAfter` giữ nguyên; `deadlockedProcesses=[1,2,3,4]` | `P0` không nằm trong tập deadlock, không được hủy oan |
| **TC6** | Biên | `Avail=(0,0)`; `P0:(1,0)/(0,1)`; `P1:(0,1)/(0,0)` *(TC2 của `detection.md`)* | `0` (`P0`) | `success=false`, `stateAfter` giữ nguyên; `detectionAfter.hasDeadlock=false` | Hệ thống không có deadlock nên từ chối hủy |
| **TC7** | Biên | Giống TC1 (`n = 2`) | `5` (ngoài phạm vi) | `success=false`, `stateAfter` giữ nguyên; `detectionAfter.deadlockedProcesses=[0,1]` | Chỉ số vượt quá số tiến trình hiện có |
| **TC8** | Biên | `Avail=(0,0)`; `P0:(1,0)/(0,1)`; `P1:(0,1)/(1,0)`; `P2:(0,0)/(1,0)` *(TC6 của `detection.md`)* | `2` (`P2`) | `success=false`, `stateAfter` giữ nguyên; `detectionAfter.deadlockedProcesses=[0,1]` | `P2` không giữ tài nguyên nên `Finish[2]=true` từ đầu, không thuộc tập deadlock |

## 7. Lưu ý đồng bộ với các module khác

- **Không sửa interface dùng chung:** Thiết kế giữ nguyên cấu trúc `RecoveryResult` và tham số hàm `terminateProcess` trong `src/core/recovery.h`.
- **Dịch chỉ số sau khi xóa hàng:** Sau khi xóa phần tử tại `processIndex`, chỉ số của các tiến trình phía sau giảm đi `1`. Vì vậy khi GUI hiển thị `detectionAfter.deadlockedProcesses` hoặc `detectionAfter.completionSequence`, cần ánh xạ chỉ số qua `stateAfter.state.processIds` để tránh hiện nhầm tên tiến trình.
- **Giữ nguyên các tiến trình không bị hủy:** `stateAfter.state.resourceIds` không đổi; các tiến trình có `Allocation = (0,...,0)` vẫn được giữ trong `stateAfter` (không tự ý xóa).
- **Trạng thái lỗi chi tiết:** `RecoveryResult` hiện chỉ có cờ `bool success` mà chưa có trường chuỗi thông báo lỗi hoặc enum trạng thái. Khi review PR, nếu nhóm GUI muốn phân biệt chi tiết lý do trả `false` (ngoài phạm vi / không có deadlock / không thuộc tập deadlock), nhờ trưởng nhóm Trần Đình Thành chốt bổ sung trường trong `recovery.h`.
- **Phân biệt `Unsafe` và `Deadlock`:** Recovery chỉ xử lý khi `detectDeadlock` báo deadlock thực sự, không áp dụng cho trạng thái `unsafe` của thuật toán Banker.