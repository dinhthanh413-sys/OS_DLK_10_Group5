# Thiết kế module Deadlock Detection

**Người thực hiện:** Nguyễn Hữu Cường · **Branch:** `feature/detection`

## 1. Deadlock Detection làm gì?

Kiểm tra xem **hiện tại** có tiến trình nào bị kẹt vĩnh viễn vì chờ tài nguyên của nhau hay không.

## 2. Đầu vào và đầu ra

Hàm: `DetectionResult detectDeadlock(const DetectionInput& input);`

| Đầu vào | Ý nghĩa |
|---|---|
| `input.state.available` (Available) | Tài nguyên đang rảnh |
| `input.state.allocation` (Allocation) | Tài nguyên mỗi tiến trình đang giữ |
| `input.request` (Request) | Tài nguyên mỗi tiến trình đang chờ thêm |

| Đầu ra | Ý nghĩa |
|---|---|
| `hasDeadlock` | Có deadlock hay không |
| `deadlockedProcesses` | Các tiến trình bị deadlock |
| `completionSequence` | Thứ tự các tiến trình được xử lý xong |
| `trace` | Mỗi khi một tiến trình được chọn: tiến trình đó, Work trước, Work sau và Finish |
| `finalWork`, `finish` | Work và Finish cuối cùng |

Dữ liệu phải được kiểm tra hợp lệ (`validateDetectionInput`) trước khi gọi hàm.

## 3. Work và Finish

- **Work:** tài nguyên đang có thể cấp. Ban đầu bằng `Available`.
- **Finish[i]:** tiến trình `Pi` đã được xác nhận là không bị kẹt hay chưa.

## 4. Pseudocode

```text
FUNCTION detectDeadlock(input):
     n ← số hàng của Allocation
     m ← độ dài của Available

     // Bước 1: khởi tạo
     Work ← bản sao của Available
     FOR i ← 0 TO n-1:
         Finish[i] ← (Allocation[i][j] = 0 với mọi j)
     completionSequence ← rỗng
     trace ← rỗng

     // Bước 2 và 3: tìm tiến trình đáp ứng được và thu hồi tài nguyên
     REPEAT:
         progressed ← false
         FOR i ← 0 TO n-1:
             IF Finish[i] = false AND Request[i][j] ≤ Work[j] với mọi j:
                 before ← Work
                 Work ← Work + Allocation[i]
                 Finish[i] ← true
                 completionSequence.append(i)
                 trace.append(i, before, Work, Finish)
                 progressed ← true
     UNTIL progressed = false

     // Bước 4: kết luận
     deadlocked ← [ i | Finish[i] = false ]
     hasDeadlock ← (deadlocked khác rỗng)

     RETURN (hasDeadlock, deadlocked, completionSequence, trace, Work, Finish)
```

`Request[i] <= Work` nghĩa là **mọi loại** tài nguyên đều phải đủ.

## 5. Ví dụ

Có 2 loại tài nguyên `(R0, R1)`. `Available = (0,0)`.

### 5.1. Có deadlock

| Tiến trình | Allocation | Request |
|---|---|---|
| P0 | (1,0) | (0,1) |
| P1 | (0,1) | (1,0) |

| Bước | Xét | Request | Work | Đủ không? | Work mới | Finish [P0,P1] |
|---|---|---|---|---|---|---|
| 1 | P0 | (0,1) | (0,0) | Không | (0,0) | [false, false] |
| 2 | P1 | (1,0) | (0,0) | Không | (0,0) | [false, false] |

**Kết quả:** `trace` rỗng, P0 và P1 deadlock. P0 chờ R1 mà P1 đang giữ, P1 chờ R0 mà P0 đang giữ.

### 5.2. Không deadlock

Đổi `Request` của P1 thành `(0,0)`.

| Bước | Xét | Request | Work | Đủ không? | Work mới | Finish [P0,P1] |
|---|---|---|---|---|---|---|
| 1 | P0 | (0,1) | (0,0) | Không | (0,0) | [false, false] |
| 2 | P1 | (0,0) | (0,0) | Có | (0,1) | [false, true] |
| 3 | P0 | (0,1) | (0,1) | Có | (1,1) | [true, true] |

**Kết quả:** không deadlock, thứ tự hoàn thành P1 → P0. `trace` có 2 phần tử (bước 2 và 3).

## 6. Test case

TC1, TC2, TC5, TC6, TC7 có 2 loại tài nguyên. Mỗi ô ghi lần lượt P0; P1; P2.

| Mã | Loại | Available | Allocation | Request | Kết quả mong đợi |
|---|---|---|---|---|---|
| TC1 | Thường | (0,0) | (1,0); (0,1) | (0,1); (1,0) | P0, P1 deadlock |
| TC2 | Thường | (0,0) | (1,0); (0,1) | (0,1); (0,0) | Không deadlock: P1, P0 |
| TC3 | Slide | (0,0,0) | Bảng dưới | Cột TC3 | Không deadlock: P0, P2, P3, P4, P1 |
| TC4 | Slide | (0,0,0) | Bảng dưới | Cột TC4 | P1, P2, P3, P4 deadlock |
| TC5 | Dễ sai: phải duyệt nhiều lượt | (0,0) | (1,0); (0,1); (1,0) | (0,1); (1,0); (0,0) | Không deadlock: P2, P1, P0 |
| TC6 | Biên: P2 không giữ gì | (0,0) | (1,0); (0,1); (0,0) | (0,1); (1,0); (1,0) | Chỉ P0, P1 deadlock |
| TC7 | Dễ sai: phải đủ từng loại | (2,1) | (1,0); (0,1) | (1,2); (3,0) | P0, P1 deadlock |

Dữ liệu TC3 và TC4 (3 loại tài nguyên A, B, C):

| Tiến trình | Allocation | Request TC3 | Request TC4 |
|---|---|---|---|
| P0 | (0,1,0) | (0,0,0) | (0,0,0) |
| P1 | (2,0,0) | (2,0,2) | (2,0,2) |
| P2 | (3,0,3) | (0,0,0) | (0,0,1) |
| P3 | (2,1,1) | (1,0,0) | (1,0,0) |
| P4 | (0,0,2) | (0,0,2) | (0,0,2) |

## 7. Lưu ý

- **Unsafe khác deadlock:** unsafe là *có thể* bị deadlock về sau, deadlock là *đang* bị kẹt.
- Tiến trình không giữ tài nguyên được đặt `Finish = true` từ đầu nên không nằm trong `completionSequence`.
