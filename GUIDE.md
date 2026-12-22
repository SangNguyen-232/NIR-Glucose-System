# Hướng dẫn chạy Project_CE

Chạy các lệnh từ thư mục `Project_CE` chứa [platformio.ini](platformio.ini). Phần firmware chỉ cần công cụ biên dịch C++, Python và PlatformIO. Các thư viện khoa học ở mục 4 chỉ dùng cho nghiên cứu trên máy tính.

## 1. Kiểm thử và biên dịch firmware

### Windows với PowerShell

Cài PlatformIO IDE trong VS Code và thêm g++ hỗ trợ C++11 vào PATH. Mở thư mục dự án trong VS Code và chờ PlatformIO khởi tạo xong. Nếu dùng PlatformIO Core độc lập, chạy lệnh trong môi trường Python đã cài PlatformIO.

```powershell
g++ --version
.\firmware\yolo.ps1 check
```

[yolo.ps1](firmware/yolo.ps1) ưu tiên môi trường của PlatformIO IDE tại `$HOME\.platformio\penv`, rồi mới tìm công cụ trong PATH.

### Linux với Bash

Cài g++ và Python 3.11 có hỗ trợ venv. Khi thiết lập lần đầu, tạo môi trường riêng cho PlatformIO.

```bash
python3.11 -m venv .venv-pio
source .venv-pio/bin/activate
python -m pip install platformio==6.1.19
python tools/firmware/check.py
```

Lần sau chỉ cần kích hoạt lại môi trường và chạy dòng cuối. Lần biên dịch đầu cần Internet để tải nền tảng ESP32 và các thư viện đã ghim phiên bản.

### Kết quả cần kiểm tra

Lệnh kiểm tra chạy lần lượt bộ thử C++ trên máy, kiểm thử Serial Monitor, biên dịch cho `yolo_uno` và mô phỏng USB với `setup()` và `loop()` của firmware. Hai tệp chính là `.pio/build/yolo_uno/firmware.bin` và `.pio/build/yolo_uno/firmware.elf`. Các bước này không mở cổng Serial hay nạp bo mạch.

## 2. Chạy từng bước khi phát triển

| Mục đích | Windows PowerShell | Linux với môi trường PlatformIO |
| --- | --- | --- |
| Kiểm thử logic C++ và ngoại vi giả lập | `.\firmware\yolo.ps1 test` | `python tools/firmware/check.py host` |
| Biên dịch firmware | `.\firmware\yolo.ps1 build` | `pio run -e yolo_uno` |
| Kiểm tra giao thức sau khi biên dịch | `.\firmware\yolo.ps1 usb` | `python tools/firmware/check.py usb` |
| Tạo `compile_commands.json` cho trình soạn thảo | `.\firmware\yolo.ps1 compiledb` | `pio run -e yolo_uno -t compiledb` |
| Liệt kê cổng khi đã nối bo | `.\firmware\yolo.ps1 ports` | `pio device list` |

Bộ thử `host` chỉ cần Python và g++. Bộ thử `usb` dùng ArduinoJson trong `.pio/libdeps/yolo_uno/`. Xem [kiến trúc](docs/ARCHITECTURE.md), [phạm vi kiểm thử](docs/TESTING.md) và [quy tắc định dạng C++](firmware/.clang-format) khi thêm driver hoặc lệnh mới.

## 3. Kiểm tra trên bo thật

1. Ngắt nguồn và xác nhận thứ tự J2.1 và J2.2 theo [bảng đấu dây](firmware/README.md#đấu-dây-trước-khi-đo). Đối chiếu với [cấu hình bo](firmware/include/board/yolo_uno.h).
2. Xác định đúng cổng, rồi làm theo [hướng dẫn nạp và mở Monitor](firmware/README.md). Thiết lập Serial là 115200 baud, kết thúc dòng bằng LF.
3. Gửi `Stop`, kiểm tra hai LED đã tắt, rồi gửi `scan`. Xác nhận ADS1115 phản hồi ở `0x49` trước khi thử `opt101`.
4. Thực hiện [các phép kiểm chứng điện và quang](docs/hardware/HARDWARE_READINESS.md). Gửi `Stop` và kiểm tra phản hồi trước khi kết thúc. Đóng Monitor không gửi lệnh dừng.

Lưu bản ghi đo riêng trong `local/`. Khung hai nhánh của bo chưa đủ ba giá trị độ hấp thụ quang cho mô hình tham chiếu.

## 4. Tùy chọn nghiên cứu trên máy tính

Có thể đọc [báo cáo](ml/results/run/REPORT.vi.md) và [ví dụ OLS](docs/study/WORKED_EXAMPLE.vi.md) ngay trong kho mã. Để tính lại, dùng Python 3.11 với các thư viện trong [pyproject.toml](pyproject.toml). Nếu đã có môi trường `.venv` phù hợp, bỏ qua bước tạo môi trường.

**Windows PowerShell với uv**

```powershell
uv venv --python 3.11 .venv
uv pip install --python .venv/Scripts/python.exe -e ".[test,lint]"
.\.venv\Scripts\python.exe tools/study/verify_results.py
```

Nếu đã cài Python 3.11, có thể thay hai lệnh đầu bằng `py -3.11 -m venv .venv` và `.\.venv\Scripts\python.exe -m pip install -e ".[test,lint]"`.

**Linux với Bash trong cửa sổ mới**

```bash
python3.11 -m venv .venv
source .venv/bin/activate
python -m pip install -e ".[test,lint]"
python tools/study/verify_results.py
```

Trình xác minh đọc kết quả hiện có và đối chiếu mã băm. Nếu có sai khác, kiểm tra tệp được báo trước khi tạo bộ kết quả mới.

### Kiểm thử và tái lập

Trên Linux sau khi kích hoạt môi trường nghiên cứu, thay `.\.venv\Scripts\python.exe` bằng `python` và `.\.venv\Scripts\ruff.exe` bằng `ruff`.

```powershell
.\.venv\Scripts\ruff.exe check ml tools firmware/monitor firmware/test/host
.\.venv\Scripts\ruff.exe format --check ml tools firmware/monitor firmware/test/host
.\.venv\Scripts\python.exe -m pytest -q -rs
```

Để tạo lại báo cáo, mô hình và biên bản kiểm thử, dùng lệnh sau. Lệnh tự chạy pytest một lần.

```powershell
.\.venv\Scripts\python.exe tools/study/run_once.py
```

**Khi thành công, lệnh thay bộ kết quả trong `ml/results/run/`.** Nếu hiệu chuẩn, kiểm thử hoặc xác minh thất bại, bộ cũ được giữ lại. Trên Windows có thể có ba ca bị bỏ qua nếu tài khoản thiếu quyền tạo liên kết tượng trưng. Xem [hướng dẫn tái lập](docs/study/REPRODUCIBILITY.md), [cách chạy dự đoán](ml/README.md) và [biên bản kiểm thử](ml/results/run/verification.json).

## 5. Tra cứu đường dẫn đã chuyển

| Trước đây | Hiện tại |
| --- | --- |
| `firmware/lib/NirBoard/`, `nir_board.h`, `nir_board.cpp` | [Cấu hình bo](firmware/include/board/), [HAL](firmware/src/hal/), [driver](firmware/src/drivers/) và [ứng dụng](firmware/src/app/) |
| Bộ đệm và giao thức Serial đặt chung với mã khác | [firmware/include/protocol/](firmware/include/protocol/) và [firmware/src/protocol/](firmware/src/protocol/) |
| Thực thi lệnh trong `main.cpp` hoặc `serial_protocol.cpp` | [firmware/src/app/commands.cpp](firmware/src/app/commands.cpp) |
| `src/glucose_ce/` và `tests/` | [ml/glucose_ce/](ml/glucose_ce/) và [ml/tests/](ml/tests/) |
| `scripts/` | [tools/study/](tools/study/) |
| `config/`, `data/`, `results/run/` | [ml/config/](ml/config/), [ml/data/](ml/data/) và [ml/results/run/](ml/results/run/) |
| `Report.pdf`, `output/` và các tài liệu kỹ thuật | [docs/hardware/](docs/hardware/) và [docs/study/](docs/study/) |

Tên gói `glucose_ce`, lệnh `glucose-ce` và môi trường `yolo_uno` vẫn giữ nguyên. Nếu từng cài gói ở chế độ editable từ `src/`, chạy lại lệnh cài đặt ở mục 4 để trỏ đến `ml/`.
