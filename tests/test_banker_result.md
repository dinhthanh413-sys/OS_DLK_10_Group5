Lệnh chạy (từ thư mục gốc repo):

```powershell
g++ -std=c++14 -Wall -Wextra src/core/banker.cpp tests/test_banker.cpp -o test_banker.exe
.\test_banker.exe
```

Môi trường: Windows, g++ 6.3.0 (MinGW.org). Tất cả test pass.
