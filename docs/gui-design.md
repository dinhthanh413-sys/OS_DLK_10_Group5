# Thiết kế Qt GUI - OS_DLK_10

## 1. Bố cục chung
- 3 tab: Banker, Detection, Recovery
- Trên cùng: số tiến trình, số loại tài nguyên, nút Tạo bảng
- Giữa: các bảng nhập dữ liệu và Available
- Nút: Mở CSV, Lưu CSV, Chạy
- Dưới: vùng kết quả từng bước

## 2. Chức năng
| Tab | Dữ liệu vào | Kết quả |
|---|---|---|
| Banker | Available, Max, Allocation | Need, an toàn hay không, chuỗi an toàn |
| Detection | Available, Allocation, Request | Có deadlock không, tiến trình bị deadlock |
| Recovery | Kết quả Detection, cách phục hồi | Từng bước kết thúc tiến trình hoặc thu hồi tài nguyên |

## 3. Xử lý dữ liệu sai
- Ô trống, chữ, số âm: báo lỗi, chỉ rõ ô, không chạy
- Banker: Allocation > Max thì báo lỗi
- CSV sai định dạng: báo lỗi, giữ dữ liệu đang có

## 4. Ví dụ Banker (tính tay)
Available = (1,1)

| Tiến trình | Allocation | Max | Need |
|---|---|---|---|
| P0 | (1,0) | (2,1) | (1,1) |
| P1 | (0,1) | (1,3) | (1,2) |
| P2 | (1,1) | (2,2) | (1,1) |

Kết quả mong đợi: an toàn, chuỗi P0 → P2 → P1.
Lý do: P0 chạy được, Work = (2,1); P2 chạy được, Work = (3,2); P1 chạy được, Work = (3,3).