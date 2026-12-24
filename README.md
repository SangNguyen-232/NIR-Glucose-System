# Project_CE · Firmware thu tín hiệu NIR trên Yolo UNO

Dự án CO4041 phát triển phần mềm nhúng cho ESP32-S3. Firmware điều khiển hai đầu ra LED, đọc AIN0 của ADS1115 trên đường tín hiệu OPT101 và xuất từng bản ghi JSON qua USB. Chế độ theo dõi TSL2591 ở J7 đã được thử bằng mô phỏng trên máy tính và còn cần kiểm tra trên bo. Dự án chưa có dữ liệu hiệu chuẩn để quy đổi tín hiệu thành nồng độ glucose.

## Bắt đầu

Tại thư mục chứa [platformio.ini](platformio.ini), dùng PowerShell với PlatformIO trên Windows:

```powershell
.\scripts\yolo.ps1 check
```

Trên Linux, chạy `python scripts/build_firmware.py` trong môi trường có PlatformIO. Cả hai lệnh biên dịch đích `yolo_uno`, kiểm tra cú pháp các script Python hỗ trợ và xác nhận đủ `firmware.bin`, `firmware.elf`, `firmware.map` mà không nạp bo hay mở cổng. Xem [hướng dẫn cài đặt và nạp firmware](docs/GUIDE.md) cho các lệnh build, flash, monitor và Docker.

## Chọn tài liệu theo công việc

| Công việc | Nơi bắt đầu |
| --- | --- |
| Đọc luồng xử lý, phân tầng module, thời điểm đổi kênh và cách dừng từng nhóm | [Kiến trúc](docs/ARCHITECTURE.md) · [main.cpp](firmware/src/main.cpp) |
| Kiểm tra chân, đường tín hiệu và những điểm còn chờ PCB | [Phần cứng](docs/hardware/HARDWARE.md) · [yolo_uno.h](firmware/include/config/yolo_uno.h) |
| Điều khiển và giải nghĩa từng bản ghi | [Giao thức Serial](firmware/README.md) · [bộ lọc Monitor](firmware/monitor/filter_led_status.py) |
| Cài đặt công cụ, biên dịch, nạp bo và đối chiếu hồ sơ thiết kế | [Hướng dẫn build & flash](docs/GUIDE.md) · [kiểm tra thiết kế](tools/hardware/check_design.py) |

## Phạm vi

- Một cấu hình firmware `yolo_uno`. GPIO18 và GPIO21 là thứ tự hai kênh trong mã. Chưa xác nhận thứ tự cáp J2, dòng LED hay bước sóng phát thực tế. Nhánh J10 và đầu vào J11 chỉ xuất hiện trong hồ sơ thiết kế.
- [Điều khiển Serial](firmware/README.md) bằng `Start` và `Stop` cho toàn bộ. Thêm `LED`, `OPT` hoặc `TSL` để thử riêng từng nhóm. Hai LED luân phiên liên tục mỗi 30 giây. Dùng `Stop LED` để tắt cả hai và giữ các cảm biến đang chạy.
- Báo cáo đi kèm nằm tại `../CO4041_Report/Baocao.pdf`. Nguồn LaTeX và bộ KiCad đối chiếu nằm cùng thư mục báo cáo, ngoài kho Git này.
- [Nghiên cứu trên phổ công bố](reference/README.md) được giữ độc lập. Ba cột độ hấp thụ của máy quang phổ nguồn không thể thay bằng hai điện áp do firmware xuất. Việc biên dịch firmware không cần gói Python của nghiên cứu.

Cấu hình ban đầu tham khảo `IoT-Env-Monitor` tại `8a9c553`. Phần tái sử dụng đi kèm [giấy phép MIT](firmware/LICENSE.IoT-Env-Monitor).
