# Project_CE · Firmware thu tín hiệu NIR trên Yolo UNO

Firmware C++ trên **ESP32-S3** điều khiển hai nhánh LED hồng ngoại, lấy mẫu OPT101 qua ADS1115 và gửi từng bản ghi JSON qua USB Serial. Với đủ cảm biến, mỗi khung đo còn có nhiệt độ TMP117 và số đếm ánh sáng nền TSL2591.

## Bắt đầu

Mở thư mục `Project_CE` chứa [platformio.ini](platformio.ini). Với PlatformIO và g++ đã cài, chạy lệnh sau trong PowerShell để kiểm thử và biên dịch, không cần kết nối bo mạch.

```powershell
.\firmware\yolo.ps1 check
```

Trên Linux, chạy `python tools/firmware/check.py` bằng môi trường có PlatformIO. Bản biên dịch nằm trong `.pio/build/yolo_uno/`.

- [Cài đặt và chạy](GUIDE.md) hướng dẫn dùng Windows, Linux và tra cứu đường dẫn sau khi chuyển thư mục.
- [Kiến trúc firmware](docs/ARCHITECTURE.md) trình bày luồng lệnh, trạng thái LED, lịch lấy mẫu và xử lý lỗi.
- [Kiểm thử](docs/TESTING.md) mô tả từng bộ kiểm thử trên máy và các bước trong CI.
- [Hướng dẫn phần cứng và Serial](firmware/README.md) có sơ đồ chân, lệnh và định dạng phản hồi.

**Trước khi nạp firmware**, đối chiếu thứ tự hai dây J2 trên mạch với [cấu hình bo](firmware/include/board/yolo_uno.h). Hai tài liệu đấu dây đang ghi khác nhau về GPIO18 và GPIO21. Xem [quy trình kiểm chứng phần cứng](docs/hardware/HARDWARE_READINESS.md).

## Tổ chức mã nguồn

| Thư mục | Trách nhiệm |
| --- | --- |
| [firmware/boards](firmware/boards/) và [board](firmware/include/board/) | Định nghĩa bo PlatformIO, ánh xạ chân, địa chỉ và thông số bus |
| [firmware/src/hal](firmware/src/hal/) | Truy cập GPIO, thời gian và I²C qua Arduino |
| [firmware/src/drivers](firmware/src/drivers/) | Điều khiển ADS1115, TMP117 và TSL2591 |
| [firmware/src/app](firmware/src/app/) | Điều phối lệnh, lịch LED, đo nền và thu mẫu từng nhánh |
| [firmware/src/protocol](firmware/src/protocol/) | Phân tích lệnh Serial và mã hóa phản hồi JSON |
| [firmware/monitor](firmware/monitor/) | Nhập lệnh và hiển thị dữ liệu trên máy tính |
| [firmware/test](firmware/test/) và [tools/firmware](tools/firmware/) | Mô phỏng ngoại vi, kiểm thử tích hợp và biên dịch |
| [docs](docs/) | Kiến trúc, yêu cầu, hồ sơ mạch và tài liệu nghiên cứu |
| [ml](ml/) và [tools/study](tools/study/) | Nghiên cứu ngoại tuyến, dữ liệu tham chiếu, kiểm thử và báo cáo |

Điểm vào là [main.cpp](firmware/src/main.cpp). Các tệp khai báo trong [firmware/include](firmware/include/) được chia theo cùng nhóm với mã triển khai trong [firmware/src](firmware/src/).

## Phạm vi dữ liệu

Firmware trả về mã ADC hoặc điện áp của hai nhánh J8 (940 nm) và J9 (850 nm). [Mô hình Python](ml/README.md) cần độ hấp thụ quang ở ba bước sóng 850, 940 và 1050 nm. Không đưa trực tiếp bản ghi USB vào mô hình hoặc điền 0 cho kênh còn thiếu. Dự án chưa xác nhận khả năng đo đường huyết trên người.

Xem [báo cáo trên 393 mẫu tham chiếu](ml/results/run/REPORT.vi.md), [giới hạn nghiên cứu](docs/SCOPE.md) và [danh mục sản phẩm](docs/DELIVERABLES.md). [Nguồn dữ liệu](docs/study/DATASET.md) và [metadata](ml/data/reference/metadata.json) ghi thông tin giấy phép.

## Nguồn tham khảo

Cấu trúc dự án và cấu hình Yolo UNO tham chiếu `IoT-Env-Monitor` tại `8a9c553`. Phần tái sử dụng kèm [thông báo giấy phép MIT](firmware/LICENSE.IoT-Env-Monitor). [Biên bản đối chiếu ban đầu](docs/REVIEW.vi.md) ghi nhận trạng thái trước khi tách các lớp firmware.
