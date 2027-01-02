<img width="1602" height="483" alt="image" src="https://github.com/user-attachments/assets/e3a5b007-431d-4405-964a-061667f45632" />
<img width="1643" height="653" alt="Screenshot 2027-01-02 152628" src="https://github.com/user-attachments/assets/a47484e2-fce9-485b-abaa-383c2349d22e" />


**Kết quả kiểm thử Recovery (02/01/2027)**
- **Người thực hiện:** Lương Vũ Phúc Cường
- **Mã nguồn:** nhánh `main`, commit `<điền kết quả git rev-parse --short HEAD>`
- **Môi trường đã chạy:** Windows, Qt Creator (`Desktop_Qt_6_12_1_MinGW_64_bit_Debug`)
- **Thời gian chạy:** `test_recovery.exe` (15:26:14) và `test_integration.exe` (15:11:13) ngày 02/01/2027
- **PR sửa lỗi:** Không phát sinh lỗi code (8/8 test Recovery và 11/11 test tích hợp đều đạt)

**1. Tám test case (`tests/test_recovery.cpp`)**

| Mã | Thao tác | Expected Result | Actual Result | Đánh giá |
| --- | --- | --- | --- | --- |
| TC1 | Hủy P0 (`basicDeadlock`) | Hủy P0, trả (1,0); hết deadlock (P1); Work (1,1) | Như expected; Avail (1,0), Work (1,1) | PASS |
| TC2 | Hủy P1 (`basicDeadlock`) | Hủy P1, trả (0,1); hết deadlock (P0); Work (1,1) | Như expected; Avail (0,1), Work (1,1) | PASS |
| TC3 | Hủy P2 (`slideDeadlock`) | Hủy P2, trả (3,0,3); hết deadlock (P0, P1, P3, P4); Work (7,2,6) | Như expected; Avail (3,0,3), Work (7,2,6) | PASS |
| TC4 | Hủy P2 (`partialRecovery`) | Hủy P2, trả (1,0); vẫn deadlock P0, P1; Work (1,0) | Như expected; Avail (1,0), Work (1,0) | PASS |
| TC5 | Chọn P0 không deadlock (`slideDeadlock`) | Từ chối hủy; deadlock P1, P2, P3, P4; xong P0; Work (0,1,0) | Như expected; Avail (0,0,0), Work (0,1,0) | PASS |
| TC6 | Chọn P0 khi không deadlock (`noDeadlock`) | Từ chối hủy; không deadlock (P1, P0); Work (1,1) | Như expected; Avail (0,0), Work (1,1) | PASS |
| TC7 | `processIndex=5` ngoài phạm vi (`basicDeadlock`) | Từ chối hủy; deadlock P0, P1; Work (0,0) | Như expected; Avail (0,0), Work (0,0) | PASS |
| TC8 | Chọn P2 giữ (0,0) (`zeroAllocProcess`) | Từ chối hủy; deadlock P0, P1; Work (0,0) | Như expected; Avail (0,0), Work (0,0) | PASS |

**Tổng:** 8/8 PASS.  
*Ghi chú: TC1–TC4 có `success=true`; TC5–TC8 có `success=false` (giữ nguyên trạng thái).

**2. Kiểm thử tích hợp (`tests/test_integration.cpp`)**

| Test case | Mô tả | Đánh giá |
| --- | --- | --- |
| `INT10 - CSV Detection and Recovery` | Đọc `data/detection_valid_deadlock.csv`, phát hiện deadlock, hủy P2, thu hồi `[3,0,3]`, còn `P0, P1, P3, P4`, hết deadlock | PASS |
| `INT11 - Reject recovery without deadlock` | Đọc `data/detection_valid_no_deadlock.csv`, từ chối hủy P0 và giữ nguyên trạng thái | PASS |

 

**3. Trace để đối chiếu trên GUI (theo `docs/recovery.md`, mục 5.3)**
Trường hợp `detection_valid_deadlock.csv` (ban đầu deadlock `P1, P2, P3, P4`): sau khi hủy `P2` (thu hồi `(3,0,3)`, `Available` mới `(3,0,3)`), thứ tự còn lại là `P0, P1, P3, P4` (`T` = true, `F` = false).

| Bước | Tiến trình | Work trước | Work sau | Finish |
| --- | --- | --- | --- | --- |
| 1 | P0 | (3,0,3) | (3,1,3) | TFFF |
| 2 | P1 | (3,1,3) | (5,1,3) | TTFF |
| 3 | P3 | (5,1,3) | (7,2,4) | TTTF |
| 4 | P4 | (7,2,4) | (7,2,6) | TTTT |

Kết luận: hết deadlock, `finalWork = (7,2,6)`.

**4. Phối hợp tích hợp GUI với Hà Anh Quân**
- Đã gửi hướng dẫn gọi `terminateProcess()`, xử lý 3 nhánh kết quả (từ chối hủy, vẫn còn deadlock, hết deadlock), lưu ý dịch chỉ số sau khi xóa hàng và 4 kịch bản test GUI lúc `<điền giờ gửi thực tế>`.
- Kết quả kiểm thử trên GUI: Chờ bản kết nối GUI từ Hà Anh Quân
