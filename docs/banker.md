# Thiết kế module Banker Algorithm (`OS_DLK_10`)

## 1. Mục tiêu và phạm vi
- Phụ trách thuật toán tránh deadlock (Banker): tính ma trận `need = max - allocation`, kiểm tra trạng thái an toàn (`checkSafety`) và xử lý yêu cầu cấp phát tài nguyên (`requestResources`).
- Tuân thủ kiến trúc C++ thuần tách biệt khỏi Qt Widgets; namespace `osdlk`, dùng kiểu dữ liệu trong `src/core/types.h` (`Resource = std::int64_t`, `Vector`, `Matrix`, `ResourceState`, `BankerInput`) và khai báo trong `src/core/banker.h`.
- Chỉ số tiến trình và tài nguyên bắt đầu từ `0` (`P0`, `P1`, ...), ID không trùng, kích thước ma trận/vector đồng nhất, giá trị tài nguyên hợp lệ là số nguyên không âm.
- **Không đồng nhất `UnsafeState` với `deadlock`:** trạng thái không an toàn (`safe = false`) nghĩa là chưa tìm được chuỗi an toàn tại thời điểm kiểm tra; deadlock chỉ xảy ra khi các tiến trình đang thực sự chờ lẫn nhau không thể tiến triển (cần kiểm tra bằng module Detection).

## 2. Đặc tả Input / Output (đối chiếu `src/core/types.h` và `src/core/banker.h`)

### 2.1. Kiểu dữ liệu liên quan
- `ResourceState`: `processIds`, `resourceIds`, `available` (`Vector`), `allocation` (`Matrix`).
- `BankerInput`: `state` (`ResourceState`), `max` (`Matrix`).
- `TraceStep`: `processIndex` (`std::size_t`), `workBefore` (`Vector`), `workAfter` (`Vector`), `finish` (`std::vector<bool>`).
- `SafetyResult`: `safe` (`bool`), `need` (`Matrix`), `safeSequence` (`std::vector<std::size_t>`), `trace` (`std::vector<TraceStep>`).
- `RequestStatus`: `Granted`, `InvalidRequest`, `ExceedsNeed`, `InsufficientAvailable`, `UnsafeState`.
- `RequestResult`: `status` (`RequestStatus`), `stateAfter` (`BankerInput`), `safety` (`SafetyResult`).

### 2.2. `checkSafety`
- **Chữ ký:** `SafetyResult checkSafety(const BankerInput& input);`
- **Input:** `const BankerInput& input` — trạng thái hiện tại (`input.state.available`, `input.state.allocation`) và ma trận nhu cầu tối đa (`input.max`).
- **Output:** `SafetyResult`
  - `safe`: `true` nếu tồn tại chuỗi an toàn cho toàn bộ tiến trình, ngược lại `false`.
  - `need`: ma trận `Need` đã tính (`max[i][j] - allocation[i][j]`).
  - `safeSequence`: thứ tự chỉ số tiến trình (`0-based`) hoàn tất an toàn (rỗng nếu `safe == false`).
  - `trace`: danh sách từng bước `TraceStep` ghi nhận `processIndex`, `workBefore`, `workAfter`, `finish`.

### 2.3. `requestResources`
- **Chữ ký:**
  ```cpp 
  RequestResult requestResources(
      const BankerInput& input,
      std::size_t processIndex,
      const Vector& request
  );
   ```
- Tham số đầu vào:
  - input: trạng thái hiện tại (ResourceState) và ma trận max của hệ thống.
  - processIndex: chỉ số tiến trình gửi yêu cầu (đánh số từ 0).
  - request: vector số lượng tài nguyên từng loại mà tiến trình xin cấp thêm.
- Giá trị trả về (RequestResult):
  - status: Granted | InvalidRequest | ExceedsNeed | InsufficientAvailable | UnsafeState.
  - stateAfter: trạng thái sau xử lý; nếu Granted là bản sao trial đã cập nhật, nếu bị từ chối hoặc hoàn tác thì giữ nguyên input.
  - safety: kết quả checkSafety(trial) khi có bước cấp phát thử; nếu không cấp phát thử thì giữ trạng thái mặc định/rỗng (với safeSequence = [] khi safe == false).
- Thứ tự kiểm tra & thống nhất với module Validation:
  - Kiểm tra hợp lệ đầu vào (kích thước vector/ma trận, processIndex < n, không có số âm, allocation <= max, kích thước request == m, đồng nhất theo chuẩn Validation). Nếu sai → trả InvalidRequest, stateAfter = input.
  - Kiểm tra request[j] <= need[processIndex][j] với mọi j. Nếu vi phạm → trả ExceedsNeed, stateAfter = input.
  - Kiểm tra request[j] <= available[j] với mọi j. Nếu thiếu → trả InsufficientAvailable, stateAfter = input.
  - Cấp phát thử trên bản sao trial (available -= request, allocation[processIndex] += request), rồi chạy checkSafety(trial):
  - Nếu safe == true: trả Granted, stateAfter = trial.
  - Nếu safe == false: hoàn tác trial (không ghi đè input), trả UnsafeState, stateAfter = input, safety.safeSequence = [].


## 3. Pseudocode
### 3.1. Tính ma trận need và kiểm tra tính hợp lệ
```text
n = input.state.allocation.size()
m = input.state.available.size()

if n == 0 or m == 0 or input.max.size() != n:
    return INVALID_INPUT
if input.state.processIds.size() != n or input.state.resourceIds.size() != m:
    return INVALID_INPUT

need = Matrix(n, Vector(m, 0))

for i = 0 .. n - 1:
    if input.state.allocation[i].size() != m or input.max[i].size() != m:
        return INVALID_INPUT
    for j = 0 .. m - 1:
        if input.state.available[j] < 0 or input.state.allocation[i][j] < 0 or input.max[i][j] < 0:
            return INVALID_INPUT
        if input.state.allocation[i][j] > input.max[i][j]:
            return INVALID_INPUT
        need[i][j] = input.max[i][j] - input.state.allocation[i][j]

```
### 3.2. Thuật toán an toàn 
```text
compute need = max - allocation (n tiến trình, m tài nguyên)
work = input.state.available
finish[0 .. n - 1] = false
safeSequence = []
trace = []

loop:
    progressed = false
    for i = 0 .. n - 1:
        if finish[i] == false and need[i] <= work:
            workBefore = work
            workAfter = work + input.state.allocation[i]
            finish[i] = true
            append i to safeSequence
            append TraceStep{i, workBefore, workAfter, copy(finish)} to trace
            work = workAfter
            progressed = true
    if progressed == false:
        break

safe = all(finish[i] == true for i in 0 .. n - 1)
return SafetyResult{safe, need, safeSequence, trace}
```
### 3.3. Xử lý yêu cầu cấp phát (requestResources)
```text
n = input.state.allocation.size()
m = input.state.available.size()

if processIndex >= n or request.size() != m or any(request[j] < 0):
    return RequestResult{RequestStatus::InvalidRequest, input, emptySafety}

compute need = max - allocation

if any(request[j] > need[processIndex][j]):
    return RequestResult{RequestStatus::ExceedsNeed, input, emptySafety}

if any(request[j] > input.state.available[j]):
    return RequestResult{RequestStatus::InsufficientAvailable, input, emptySafety}

# Cấp phát thử trên bản sao (không sửa trực tiếp input)
trial = input
for j = 0 .. m - 1:
    trial.state.available[j] -= request[j]
    trial.state.allocation[processIndex][j] += request[j]

safety = checkSafety(trial)

if safety.safe == true:
    return RequestResult{RequestStatus::Granted, trial, safety}
else:
    # Hoàn tác: trả về trạng thái gốc input
    safety.safeSequence = []
    return RequestResult{RequestStatus::UnsafeState, input, safety}
```

## 4. Ví dụ tính tay, trace và test cases mong đợi
### 4.1. Ca Safe

available = (0, 0)
allocation: P0 = (1, 0), P1 = (0, 1)
max: P0 = (1, 1), P1 = (0, 1)
need = max - allocation: P0 = (0, 1), P1 = (0, 0)

| Bước | `processIndex` | `workBefore` | Điều kiện `need[i] <= workBefore` | `workAfter` | `finish` sau bước | `safeSequence` |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| 1 | `1` (`P1`) | `(0, 0)` | Đúng (`(0, 0) <= (0, 0)`) | `(0, 1)` | `[false, true]` | `[1]` |
| 2 | `0` (`P0`) | `(0, 1)` | Đúng (`(0, 1) <= (0, 1)`) | `(1, 1)` | `[true, true]` | `[1, 0]` |

Expected Result: safe = true, safeSequence = [1, 0] (P1 -> P0).

### 4.2. Ca Unsafe (không có chuỗi an toàn, chưa chắc deadlock)
- Tổng tài nguyên tham chiếu: `(3, 2)` (mọi hàng của `max` đều `<= (3, 2)`)
- `available = (0, 1)`
- `allocation`: `P0 = (2, 0)`, `P1 = (1, 1)` (tổng đang giữ `(3, 1)`, cộng `available` đúng `(3, 2)`)
- `max`: `P0 = (3, 2)`, `P1 = (2, 2)`
- `need = max - allocation`: `P0 = (1, 2)`, `P1 = (1, 1)`
- Ở bước 1 với `work = (0, 1)`: `P0` thiếu tài nguyên loại 0 (`need[0][0] = 1 > work[0] = 0`), `P1` thiếu tài nguyên loại 1 (`need[1][1] = 1 > work[1] = 1`) → không tiến trình nào chạy được.
- Expected Result: `safe = false`, `safeSequence = []`, `trace = []` (không kết luận deadlock ngay).



### 4.3. Các ca `requestResources` (Granted, từ chối và hoàn tác)
- **`Granted`:** Trên trạng thái `available = (1, 1)`, `allocation: P0 = (1, 0), P1 = (0, 1)`, `max: P0 = (2, 1), P1 = (1, 2)` (`need: P0 = (1, 1), P1 = (1, 1)`), gọi `requestResources(input, 0, {1, 0})`. Cấp phát thử thành `trial.available = (0, 1)`, `trial.allocation[0] = (2, 0)`. `checkSafety(trial)` cho `safe = true`, `safeSequence = [0, 1]` → giữ `trial`, `status = Granted`, `stateAfter = trial`.
- **`UnsafeState` (cấp phát thử rồi hoàn tác):** Trên trạng thái `available = (1, 0)`, `allocation: P0 = (0, 0), P1 = (1, 0)`, `max: P0 = (1, 1), P1 = (2, 1)` (`need: P0 = (1, 1), P1 = (1, 1)`), gọi `requestResources(input, 1, {1, 0})`. Cấp phát thử thành `trial.available = (0, 0)`, `trial.allocation[1] = (2, 0)`. `checkSafety(trial)` cho `safe = false`, `safeSequence = []` → hoàn tác, `status = UnsafeState`, `stateAfter = input`.
- **`ExceedsNeed`:** Trên ca 4.1, gọi `requestResources(input, 1, {0, 1})` → `request > need[1] = (0, 0)` → `status = ExceedsNeed`, `stateAfter = input`.
- **`InsufficientAvailable`:** Trên ca 4.1, gọi `requestResources(input, 0, {0, 1})` → `request > available = (0, 0)` → `status = InsufficientAvailable`, `stateAfter = input`.
- **`InvalidRequest`:** Gọi `requestResources(input, 5, {0, 0})` hoặc `request` sai số chiều / có số âm → `status = InvalidRequest`, `stateAfter = input`.

## 5. Ghi chú bàn giao 31/12/2026
GHI CHÚ: chưa điền "Actual Result" vì chưa chạy code 
