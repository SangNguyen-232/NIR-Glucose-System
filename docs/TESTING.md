# Kiểm thử phần mềm nhúng

Các lệnh trong trang này chạy tại thư mục `Project_CE`. Chúng không nạp firmware hoặc mở cổng Serial. Kiểm tra thiết bị thật có [quy trình riêng](hardware/HARDWARE_READINESS.md).

## Chạy trọn bộ

Trên Windows, dùng PowerShell sau khi cài PlatformIO và thêm `g++.exe` vào PATH.

```powershell
.\firmware\yolo.ps1 check
```

Trên Linux, gọi [cùng chương trình kiểm thử](../tools/firmware/check.py) bằng Python có cài PlatformIO.

```bash
python tools/firmware/check.py
```

Chương trình dừng ở bước đầu tiên trả mã lỗi. Cần Internet trong lần đầu tải nền tảng ESP32 và các thư viện đã ghim trong [platformio.ini](../platformio.ini).

| Bước | Phạm vi kiểm tra | Chạy riêng |
| --- | --- | --- |
| 1. C++ trên máy tính | GPIO, I²C, lịch LED qua tràn bộ đếm, ADC bận hoặc mất phản hồi, lỗi khi đo, lệnh khi bus chưa sẵn sàng | `python tools/firmware/check.py host` |
| 2. Serial Monitor | Chỉnh sửa lệnh, nhận bản ghi từng phần, kiểm tra dữ liệu và hiển thị lỗi | `python tools/firmware/check.py monitor` |
| 3. Biên dịch đích | Tất cả mã sản phẩm với Arduino ESP32-S3, Wire, NeoPixel và ArduinoJson | `pio run -e yolo_uno` |
| 4. Tích hợp USB | Thực thi `setup()` và `loop()` thật với ngoại vi giả lập, sau đó đọc JSON đầu ra bằng ArduinoJson | `python tools/firmware/check.py usb` |

Bước 1 chỉ cần Python và g++ hỗ trợ C++11. Bước 4 dùng header của ArduinoJson trong `.pio/libdeps/yolo_uno/` sau bước 3. Trên Windows, `.\firmware\yolo.ps1 test` chạy bước 1 và `.\firmware\yolo.ps1 usb` chạy bước 4.

## Khi thay đổi mã

- **Chân và driver.** [Mô phỏng GPIO và I²C](../firmware/test/host/test_nir_board.cpp) dùng thứ tự J8 và J9 độc lập với cấu hình để phát hiện hoán đổi chân. Xác nhận lỗi bus và lỗi đọc lại GPIO đều không tạo khung thành công giả.
- **Lịch và lệnh.** [Kiểm thử USB](../firmware/test/integration/test_serial_usb.cpp) bao gồm lệnh bị chia nhỏ, dữ liệu quá dài, thời điểm `Stop` trùng biên pha và 100 byte rác tại thời điểm cần đổi kênh hoặc phát hiện lỗi GPIO. Hai ca khác mô phỏng mất tín hiệu điều khiển LED ngay trước lệnh `opt101` và trong lúc ADC chuyển đổi mẫu định kỳ. Cả hai đều phải trả lỗi, bỏ số đo và dừng lịch.
- **Định dạng bản ghi.** Kiểm tra đồng thời [bộ mã hóa JSON](../firmware/src/protocol/serial_protocol.cpp) và [bộ lọc Monitor](../firmware/monitor/filter_led_status.py). Đối chiếu trường hợp hợp lệ và lỗi trong [test_monitor_input.py](../firmware/test/host/test_monitor_input.py).
- **Nghiên cứu ngoại tuyến.** Chạy `python tools/study/verify_results.py` trong môi trường [Python 3.11 của nghiên cứu](study/REPRODUCIBILITY.md). Lệnh này kiểm tra kết quả có sẵn và hoạt động riêng với các kiểm thử firmware.

## Bằng chứng và giới hạn

[Workflow](../.github/workflows/tests.yml) tách công việc biên dịch firmware khỏi công việc nghiên cứu. Sau khi chạy thành công, phần firmware của CI lưu `firmware.bin` và `firmware.elf`. Báo cáo dung lượng của PlatformIO cho biết kích thước ứng dụng và RAM tĩnh. Cần đo thêm thời gian thực thi, stack, heap và tín hiệu điện, quang trên bo thực.
