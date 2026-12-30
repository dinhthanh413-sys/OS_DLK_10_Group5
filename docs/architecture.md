
# OS_DLK_10 – Kiến trúc kỹ thuật

## 1. Kiến trúc

- Ngôn ngữ: C++17.
- Giao diện: Qt Widgets.
- Build: CMake, MinGW.
- Quản lý mã nguồn: GitHub.

Luồng xử lý:
GUI → CSV và Validation → Algorithm → Result → GUI.

## 2. Cấu trúc dữ liệu chung

Sử dụng các kiểu dữ liệu trong src/core/types.h.

- Vector: số lượng tài nguyên theo từng loại.
- Matrix: ma trận tiến trình và tài nguyên.
- ResourceState: trạng thái cấp phát tài nguyên.
- BankerInput: ResourceState và Max.
- DetectionInput: ResourceState và Request.

Chỉ số tiến trình và tài nguyên bắt đầu từ 0.
Các ma trận phải thống nhất số hàng và cột.
Giá trị tài nguyên là số nguyên không âm.
ID tiến trình và tài nguyên không được trùng.

## 3. Phân chia module

### Banker
- Header: src/core/banker.h
- Implementation: src/core/banker.cpp
- Hàm: checkSafety, requestResources.
- Kiểm tra Need, Safe Sequence và cấp phát thử.
- Nếu từ chối cấp phát, giữ nguyên dữ liệu ban đầu.

### Deadlock Detection
- Header: src/core/detection.h
- Implementation: src/core/detection.cpp
- Hàm: detectDeadlock.
- Sử dụng Work, Finish và Request.
- Trả về danh sách tiến trình deadlock.
- Tiến trình không giữ tài nguyên được đánh dấu
  Finish = true khi khởi tạo thuật toán Detection.

### Recovery
- Header: src/core/recovery.h
- Implementation: src/core/recovery.cpp
- Hàm: terminateProcess.
- Giải phóng tài nguyên của tiến trình được chọn.
- Xóa hàng tương ứng khỏi dữ liệu trạng thái.
- Chạy lại Detection để kiểm tra kết quả.

### CSV và Validation
- Header: src/csv/csv.h
- Implementation: src/csv/csv.cpp
- Kiểm tra cấu trúc và tính hợp lệ của dữ liệu.
- Import dữ liệu và export kết quả.
- Thống nhất định dạng CSV trước khi hiện thực.

### GUI
- Thư mục: src/gui/
- Nhập liệu, hiển thị ma trận và kết quả.
- Gọi các hàm xử lý từ module tương ứng.
- Không viết lại thuật toán trong giao diện.

## 4. Nguyên tắc phát triển

- Kiểm tra dữ liệu trước khi gọi thuật toán.
- Không tự ý thay đổi interface dùng chung.
- Không đưa thư mục build và cấu hình cá nhân lên GitHub.
- Mỗi module có test thường, test biên và test dễ sai.
- Ghi rõ Expected Result và Actual Result.
- Trưởng nhóm cập nhật CMake khi tích hợp file cpp.
- Làm việc trên branch riêng và tạo Pull Request.
