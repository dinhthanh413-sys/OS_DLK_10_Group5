# OS_DLK_10 – Thiết kế CSV Schema & Quy tắc Validation

- **Module:** CSV và Data Validation (`src/csv/csv.h`, `src/csv/csv.cpp`)
- **Phụ trách:** Thúy Nga
- **Ngày:** 31/12/2026
- **Trạng thái:** Chờ chốt schema trước khi viết parser

---

## 1. Cấu trúc dữ liệu liên kết

Bám sát `src/core/types.h`, `banker.h`, `detection.h`, `recovery.h` và `src/csv/csv.h`:

- `Resource = std::int64_t` (số nguyên không âm, `0` đến `9223372036854775807`).
- Chỉ số tiến trình và tài nguyên bắt đầu từ `0`, giữ đúng thứ tự xuất hiện trong file.
- Mỗi hàm `importBankerCSV(path)` và `importDetectionCSV(path)` nhận **1 file CSV**, gộp dữ liệu đầu vào và phân biệt bằng cột `section`.

---

## 2. Quy định định dạng file chung

| Thuộc tính | Quy định |
|---|---|
| Mã hóa | UTF-8 (parser tự bỏ BOM nếu có) |
| Dấu phân cách | Dấu phẩy `,` |
| Xuống dòng | Hỗ trợ `LF` (`\n`) và `CRLF` (`\r\n`) |
| Dòng trống / khoảng trắng | Bỏ qua dòng trống; trim khoảng trắng đầu/cuối mỗi ô |
| Comment | Không hỗ trợ dòng `#` |
| Header | Dòng đầu tiên: `section,process_id,<R_0>,<R_1>,...,<R_{m-1}>` |
| Số cột tài nguyên | **Linh hoạt (`m >= 1`)**, đọc động từ header, không cố định `A, B, C` |
| Thứ tự cột | Cột 0: `section` · Cột 1: `process_id` · Cột `2..(m+1)`: ID tài nguyên |
| ID tiến trình / tài nguyên | Phân biệt hoa/thường, không rỗng, không trùng, không chứa `,` |

---

## 3. Định dạng CSV đầu vào (Import)

### 3.1. Banker (`importBankerCSV`)

- `section` hợp lệ (viết hoa): **`AVAILABLE`**, **`ALLOCATION`**, **`MAX`**.
- Có **đúng 1 dòng** `AVAILABLE` (cột `process_id` để trống).
- `ALLOCATION` xác định `processIds` theo thứ tự `0..(n-1)`.
- `MAX` phải có cùng tập ID và cùng thứ tự tiến trình với `ALLOCATION`.

```csv
section,process_id,A,B,C
AVAILABLE,,3,3,2
ALLOCATION,P0,0,1,0
ALLOCATION,P1,2,0,0
ALLOCATION,P2,3,0,2
ALLOCATION,P3,2,1,1
ALLOCATION,P4,0,0,2
MAX,P0,7,5,3
MAX,P1,3,2,2
MAX,P2,9,0,2
MAX,P3,2,2,2
MAX,P4,4,3,3
```

### 3.2. Deadlock Detection (`importDetectionCSV`)

- `section` hợp lệ (viết hoa): **`AVAILABLE`**, **`ALLOCATION`**, **`REQUEST`**.
- Có **đúng 1 dòng** `AVAILABLE` (cột `process_id` để trống).
- `ALLOCATION` xác định `processIds` theo thứ tự `0..(n-1)`.
- `REQUEST` phải có cùng tập ID và cùng thứ tự tiến trình với `ALLOCATION`.
- Cho phép `REQUEST[i][j] > AVAILABLE[j]`.

```csv
section,process_id,A,B,C
AVAILABLE,,0,0,0
ALLOCATION,P0,0,1,0
ALLOCATION,P1,2,0,0
ALLOCATION,P2,3,0,3
ALLOCATION,P3,2,1,1
ALLOCATION,P4,0,0,2
REQUEST,P0,0,0,0
REQUEST,P1,2,0,2
REQUEST,P2,0,0,1
REQUEST,P3,1,0,0
REQUEST,P4,0,0,2
```

---

## 4. Quy tắc kiểm tra dữ liệu (Validation)

### 4.1. Lỗi đọc file & cú pháp (trong `import*CSV`)

1. File không tồn tại hoặc không thể mở đọc.
2. File rỗng hoặc thiếu header.
3. Hai cột đầu không phải `section,process_id` hoặc không có cột tài nguyên (`m == 0`).
4. ID tài nguyên rỗng hoặc trùng lặp trên header.
5. Thiếu/thừa dòng `AVAILABLE`, hoặc ô `process_id` ở dòng `AVAILABLE` không trống.
6. `section` không hợp lệ (sai tên, không viết hoa, nhầm `MAX` / `REQUEST`).
7. Số cột khác `2 + m`.
8. Giá trị tài nguyên không hợp lệ: ô trống, không phải số nguyên hệ 10 (`abc`, `3a`, `1.5`, `+1`, `1e5`), số âm, hoặc tràn `std::int64_t`.
9. Thiếu phần `ALLOCATION`, `MAX` (Banker) hoặc `REQUEST` (Detection).
10. `process_id` rỗng, trùng lặp trong cùng section, hoặc `MAX` / `REQUEST` không khớp tập ID và thứ tự của `ALLOCATION`.

### 4.2. Lỗi logic trên struct (`validate*Input`)

1. `resourceIds` không rỗng (`m >= 1`), không có ID rỗng hoặc trùng.
2. `processIds` không rỗng (`n >= 1`), không có ID rỗng hoặc trùng.
3. `available.size() == m`.
4. `allocation` có kích thước `n x m`.
5. `max` (Banker) / `request` (Detection) có kích thước `n x m`.
6. Mọi giá trị trong `available`, `allocation`, `max` / `request` đều `>= 0`.
7. **Riêng Banker:** `allocation[i][j] <= max[i][j]`.
8. Hợp lệ trả `valid = true`, `errors` rỗng; có lỗi trả `valid = false` kèm danh sách lỗi ghi rõ `(section, process_id, resource_id)`.

---

## 5. Định dạng CSV xuất kết quả (Export)

Xuất bảng 2 cột `field,value` (UTF-8, phân cách bằng `,`):

- `bool` ghi `true` / `false`.
- Vector và danh sách nối bằng dấu `;` (để trống nếu rỗng).
- Chỉ số tiến trình trong `SafetyResult` và `DetectionResult` bắt đầu từ `0`.
- Mỗi bước `trace` xuất đủ 4 dòng: `process_index`, `work_before`, `work_after`, `finish`.

### 5.1. `exportBankerCSV` (`SafetyResult`)

```csv
field,value
safe,true
safe_sequence,1;3;4;0;2
need_row_count,5
need_row_0,7;4;3
need_row_1,1;2;2
need_row_2,6;0;0
need_row_3,0;1;1
need_row_4,4;3;1
trace_count,5
trace_0_process_index,1
trace_0_work_before,3;3;2
trace_0_work_after,5;3;2
trace_0_finish,false;true;false;false;false
trace_1_process_index,3
trace_1_work_before,5;3;2
trace_1_work_after,7;4;3
trace_1_finish,false;true;false;true;false
```
*(Lặp tương tự cho các bước `trace` còn lại.)*

### 5.2. `exportDetectionCSV` (`DetectionResult`)

```csv
field,value
has_deadlock,true
deadlocked_processes,1;2;3;4
completion_sequence,0
final_work,0;1;0
finish,true;false;false;false;false
trace_count,1
trace_0_process_index,0
trace_0_work_before,0;0;0
trace_0_work_after,0;1;0
trace_0_finish,true;false;false;false;false
```

### 5.3. `exportRecoveryCSV` (`RecoveryResult`)

```csv
field,value
success,true
terminated_process_id,P2
released_resources,3;0;3
state_after_process_ids,P0;P1;P3;P4
state_after_resource_ids,A;B;C
state_after_available,3;0;3
state_after_allocation_row_count,4
state_after_allocation_row_0,0;1;0
state_after_allocation_row_1,2;0;0
state_after_allocation_row_2,2;1;1
state_after_allocation_row_3,0;0;2
state_after_request_row_count,4
state_after_request_row_0,0;0;0
state_after_request_row_1,2;0;2
state_after_request_row_2,1;0;0
state_after_request_row_3,0;0;2
detection_after_has_deadlock,false
detection_after_deadlocked_processes,
detection_after_completion_sequence,0;1;2;3
detection_after_final_work,7;2;6
detection_after_finish,true;true;true;true
detection_after_trace_count,4
detection_after_trace_0_process_index,0
detection_after_trace_0_work_before,3;0;3
detection_after_trace_0_work_after,3;1;3
detection_after_trace_0_finish,true;false;false;false
```
*(Lặp tương tự cho các bước `detection_after_trace` còn lại.)*

---

## 6. Điểm cần chốt khi review PR

1. `importBankerCSV` / `importDetectionCSV` ném `std::runtime_error` khi lỗi file hoặc cú pháp (giữ nguyên header `csv.h`).
2. `MAX` / `REQUEST` bắt buộc đúng thứ tự `process_id` của `ALLOCATION` hay cho phép khác thứ tự rồi map theo ID.
3. Chặn trường hợp biên `n == 0` (yêu cầu `n >= 1, m >= 1`).

---

## 7. Bộ file kiểm thử mẫu (`data/`)

| ID | File (`data/`) | Phân loại | Mô tả | Expected Result |
|---|---|---|---|---|
| T01 | `banker_valid_safe.csv` | Banker – Thường | 5 tiến trình, 3 tài nguyên (`A,B,C`), `Available=(3,3,2)` | **PASS**; Safe (`P1→P3→P4→P0→P2`) |
| T02 | `banker_valid_unsafe.csv` | Banker – Thường | 2 tiến trình, 2 tài nguyên (`A,B`), `Available=(1,0)` | **PASS**; Unsafe |
| T03 | `banker_boundary_zero.csv` | Banker – Biên | 1 tiến trình `P0`, 1 tài nguyên `R0`, toàn bộ giá trị `= 0` | **PASS**; Safe (`P0`) |
| T04 | `banker_invalid_negative.csv` | Banker – Sai định dạng | `AVAILABLE` chứa `-1` ở tài nguyên `A` | **FAIL** (lỗi số âm) |
| T05 | `banker_invalid_non_numeric.csv` | Banker – Sai định dạng | `AVAILABLE` chứa `abc` ở tài nguyên `B` | **FAIL** (không phải số nguyên) |
| T06 | `banker_invalid_dimensions.csv` | Banker – Sai định dạng | Header 3 tài nguyên, `ALLOCATION,P0` chỉ có 2 giá trị | **FAIL** (sai số cột) |
| T07 | `banker_invalid_alloc_gt_max.csv` | Banker – Sai logic | `(P0, A)`: `Allocation = 3 > Max = 2` | **FAIL** (`Allocation > Max`) |
| T08 | `banker_invalid_duplicate_id.csv` | Banker – Sai định dạng | Trùng `process_id = P0` trong `ALLOCATION` và `MAX` | **FAIL** (trùng ID) |
| T09 | `detection_valid_no_deadlock.csv` | Detection – Thường | 5 tiến trình, 3 tài nguyên (`A,B,C`), `Available=(0,0,0)` | **PASS**; Không deadlock |
| T10 | `detection_valid_deadlock.csv` | Detection – Thường | Giống T09, đổi `Request` của `P2` thành `(0,0,1)` | **PASS**; Deadlock (`P1, P2, P3, P4`) |
| T11 | `detection_boundary_zero_alloc.csv` | Detection – Biên | `P0` giữ `(0,0)` nhưng `Request=(5,5)`; `P1, P2` chờ vòng | **PASS**; Deadlock (`P1, P2`); `P0` không deadlock |
| T12 | `detection_invalid_wrong_section.csv` | Detection – Sai định dạng | File Detection dùng `section = MAX` thay vì `REQUEST` | **FAIL** (sai `section`, thiếu `REQUEST`) |
