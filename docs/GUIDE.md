# Biên dịch, nạp và vận hành firmware

Chạy các lệnh từ thư mục gốc `Project_CE`. Lần đầu cần mạng để tải gói. Có một môi trường PlatformIO là `yolo_uno`. [Cấu hình](../platformio.ini) ghim Espressif32 7.1.3, ArduinoJson 7.4.3 và Adafruit NeoPixel 1.15.5.

## Windows

Cài PlatformIO IDE trong VS Code hoặc PlatformIO Core. [yolo.ps1](../scripts/yolo.ps1) tìm PlatformIO trong `$HOME\.platformio\penv`, sau đó mới dùng `PATH`. Nếu dùng Core độc lập, kích hoạt môi trường chứa cả Python và PlatformIO.

```powershell
.\scripts\yolo.ps1 check
```

## Linux

```sh
python3.11 -m venv .venv-pio
. .venv-pio/bin/activate
python -m pip install platformio==6.2.0
python scripts/build_firmware.py
```

## Chạy từng phần

| Mục đích | PowerShell | Linux |
| --- | --- | --- |
| Biên dịch đích | `.\scripts\yolo.ps1 build` | `pio run -e yolo_uno` |
| Biên dịch và xác nhận artifact + script | `.\scripts\yolo.ps1 check` | `python scripts/build_firmware.py` |
| Tạo chỉ mục cho trình soạn thảo | `.\scripts\yolo.ps1 compiledb` | `pio run -e yolo_uno -t compiledb` |
| Liệt kê cổng | `.\scripts\yolo.ps1 ports` | `pio device list` |
| So sánh với hồ sơ CO4041 bên cạnh kho mã | `python tools/hardware/check_design.py` | `python tools/hardware/check_design.py` |

PlatformIO ghi ứng dụng `firmware.bin`, tệp ký hiệu `firmware.elf` và bản đồ liên kết `firmware.map` trong `.pio/build/yolo_uno/`. Tệp `compile_commands.json` nằm ở gốc sau khi chạy `compiledb`. Tạo lại chỉ mục nếu đổi cấu hình hoặc di chuyển thư mục.

## Kiểm thử Serial trên Linux

Sau khi biên dịch đích `yolo_uno` để cài ArduinoJson, có thể chạy [kiểm thử lệnh chung và theo nhóm](../tests/serial.cpp) bằng G++ trên máy tính.

```sh
g++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/include -I.pio/libdeps/yolo_uno/ArduinoJson/src \
    tests/serial.cpp firmware/src/app/*.cpp firmware/src/drivers/*.cpp \
    firmware/src/protocol/serial_protocol.cpp -o .pio/build/test-serial && .pio/build/test-serial
```

Chạy `python -m unittest discover -s tests -v` trong môi trường Python đã cài PlatformIO để kiểm tra thêm bộ lọc Monitor. Các lệnh kết thúc với mã 0 khi đạt. Kiểm thử dùng đồng hồ, GPIO và I²C giả lập để chạy mã điều khiển và tạo JSON. Khi có bo, dùng [quy trình đo](../firmware/README.md) để kiểm tra đường dây và đáp ứng của cảm biến thật.

## Docker

Dùng Docker với Linux containers và BuildKit. [Dockerfile](../Dockerfile) chạy [scripts/build_firmware.py](../scripts/build_firmware.py), rồi xuất ba tệp build vào thư mục cục bộ.

```sh
docker build --target firmware --output type=local,dest=./build/docker-firmware .
```

## Khi có bo phù hợp

Xác nhận phiên bản Yolo UNO, dung lượng Flash, đường nguồn, thứ tự cáp và [các điểm cần kiểm tra trên PCB](hardware/HARDWARE.md). Cấu hình đang dùng bảng phân vùng Flash 8 MB. [Thông tin của OhStem](https://ohstem.vn/san-pham/yolo-uno/) ghi hai dung lượng Flash khác nhau ở phần mô tả và bảng thông số. Cần đối chiếu trực tiếp phiên bản bo trước khi nạp.

**Nạp sẽ thay chương trình trên bo.** Đóng trình giữ cổng, dùng `ports` để chọn cổng chính xác. Đặt biến `$port` theo tên cổng vừa xác nhận. Nếu cổng đổi sau khi nạp, liệt kê lại.

```powershell
$port = Read-Host 'Cổng COM đã xác nhận'
.\scripts\yolo.ps1 upload -Port $port
.\scripts\yolo.ps1 monitor -Port $port
```

Trên Linux, đặt biến `PORT` theo kết quả `pio device list` rồi chạy `pio run -e yolo_uno -t upload --upload-port "$PORT"` và `pio device monitor -e yolo_uno --port "$PORT"`. Đọc [quy trình Serial](../firmware/README.md) trước khi điều khiển các đầu ra. Chỉ gửi `Start` hoặc `Start LED` sau khi đã kiểm tra điều kiện vận hành của nhánh LED.

## Dữ liệu cục bộ

Khi mở hoặc kết nối lại, PlatformIO Monitor của dự án gửi `Stop` để dừng cả ba nhóm. Chờ dòng `LED 1: OFF, LED 2: OFF | OPT: OFF | TLS: OFF` trước khi bắt đầu phiên mới.

Lưu bản ghi JSON gốc vào `local/` cùng định danh bo, bản build, sơ đồ nối dây, lệnh, điều kiện thu và mốc thời gian. Bộ lọc Monitor dùng để đọc nhanh, có thể rút gọn trường. Muốn lưu nguyên JSON, dùng trình đọc Serial không định dạng lại dữ liệu. Không lưu hồ sơ đo trong thư mục build.

Nếu đã cài gói nghiên cứu ở chế độ editable trước khi tách thư mục, chạy lại lệnh cài từ [reference/](../reference/README.md) trong môi trường riêng của nghiên cứu.
