<img width="1513" height="748" alt="Screenshot 2027-01-01 121712" src="https://github.com/user-attachments/assets/5bf12a9e-e48f-4be4-ba32-2a1a3ef9ee54" />
<img width="1486" height="773" alt="Screenshot 2027-01-02 113457" src="https://github.com/user-attachments/assets/61a5189e-7a0f-4cd3-a22c-dde257ec0a2f" />
**Kết quả kiểm thử Deadlock Detection (02/01)**  
- **Người thực hiện:** Nguyễn Hữu Cường  
- **Mã nguồn:** nhánh `main`, commit `3887d64`  
- **Môi trường đã chạy:** Windows, MinGW g++ 15.2.0
**1. Bảy test case (**`tests/test_detection.cpp`**)**  
  
|  |  |  |  |  
| - | - | - | - |  
| **Mã** |  **Expected Result** |  **Actual Result** |  **Đánh giá** |  
| TC1 |  Deadlock P0, P1 |  Deadlock P0, P1; Work (0,0) |  PASS |  
| TC2 |  Không deadlock: P1, P0 |  Không deadlock: P1, P0; Work (1,1) |  PASS |  
| TC3 |  Không deadlock: P0, P2, P3, P4, P1 |  Như expected; Work (7,2,6) |  PASS |  
| TC4 |  Deadlock P1, P2, P3, P4 |  Như expected; Work (0,1,0) |  PASS |  
| TC5 |  Không deadlock: P2, P1, P0 |  Như expected; Work (2,1) |  PASS |  
| TC6 |  Deadlock chỉ P0, P1 |  Như expected; Work (0,0) |  PASS |  
| TC7 |  Deadlock P0, P1 |  Như expected; Work (2,1) |  PASS |  
  
   
**Tổng:** 7/7 PASS.  
**2. Đối chiếu file CSV (import, validate, detect)**  
  
|  |  |  |  |  
| - | - | - | - |  
| **File trong `data/`** |  **Expected** |  **Actual** |  **Đánh giá** |  
| `detection_valid_no_deadlock.csv` |  Không deadlock |  Không deadlock; P0, P2, P3, P4, P1; Work (7,2,6) |  PASS |  
| `detection_valid_deadlock.csv` |  Deadlock P1, P2, P3, P4 |  Deadlock P1, P2, P3, P4; hoàn thành P0; Work (0,1,0) |  PASS |  
  
   
Kiểm tra thêm: `detection_boundary_zero_alloc.csv` cho deadlock P1, P2; P0 không giữ tài nguyên nên không bị tính.  
`tests/test_integration.cpp`: 11/11 PASS.  
**3. Trace để đối chiếu trên GUI**  
Finish viết theo thứ tự P0..P4, `T` = true, `F` = false.  
**Không deadlock**  
  
|  |  |  |  |  |  
| - | - | - | - | - |  
| **Bước** |  **Tiến trình** |  **Work trước** |  **Work sau** |  **Finish** |  
| 1 |  P0 |  (0,0,0) |  (0,1,0) |  TFFFF |  
| 2 |  P2 |  (0,1,0) |  (3,1,3) |  TFTFF |  
| 3 |  P3 |  (3,1,3) |  (5,2,4) |  TFTTF |  
| 4 |  P4 |  (5,2,4) |  (5,2,6) |  TFTTT |  
| 5 |  P1 |  (5,2,6) |  (7,2,6) |  TTTTT |  
  
   
**Có deadlock**  
  
|  |  |  |  |  |  
| - | - | - | - | - |  
| **Bước** |  **Tiến trình** |  **Work trước** |  **Work sau** |  **Finish** |  
| 1 |  P0 |  (0,0,0) |  (0,1,0) |  TFFFF |  
  
   
Kết luận: deadlock P1, P2, P3, P4.  
