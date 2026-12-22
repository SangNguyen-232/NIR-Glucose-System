# Kiến trúc firmware NIR

Firmware chạy trên Yolo UNO ESP32-S3 với Arduino và PlatformIO. Mỗi vòng lặp xử lý một phần dữ liệu Serial, cập nhật trạng thái LED và kiểm tra lịch lấy mẫu. Chỉ vòng lặp này điều khiển hai kênh NIR và truy cập bus I²C.

## Luồng lệnh và dữ liệu

```mermaid
flowchart TD
    USB["USB CDC · 115200 baud"] <--> Serial["protocol · lệnh và JSON"]
    Serial <--> Main["main.cpp · setup / loop"]
    Main --> Boot["board · khởi động Yolo UNO"]
    Main <--> Commands["app/commands · thực thi lệnh"]
    Commands --> LED["app/led_controller · trạng thái LED"]
    Commands --> Acquisition["app/acquisition · thu mẫu"]
    Commands --> ADS["drivers/ads1115"]
    Acquisition --> LED
    Acquisition --> ADS
    Acquisition --> Sensors["drivers/tmp117 · drivers/tsl2591"]
    ADS --> I2C["hal/i2c · Wire"]
    Sensors --> I2C
    Acquisition --> I2C
    Acquisition --> GPIO["hal/leds · GPIO"]
    LED --> GPIO
    LED --> Clock["hal/clock · thời gian"]
```

| Thành phần | Trách nhiệm | Khi nào cần sửa |
| --- | --- | --- |
| [board/yolo_uno.h](../firmware/include/board/yolo_uno.h), [startup.cpp](../firmware/src/board/startup.cpp) | Ánh xạ chân, địa chỉ, cấu hình bus, tắt pixel và nháy D13 | Thay đổi phiên bản bo hoặc dây nối đã xác minh |
| [hal](../firmware/src/hal/) | Chuyển thao tác chân, thời gian và giao dịch I²C thành lời gọi Arduino | Đổi lớp truy cập phần cứng hoặc môi trường mô phỏng |
| [drivers](../firmware/src/drivers/) | Chọn thanh ghi, kiểm tra phản hồi, thời hạn chờ và thứ tự byte từng IC | Thay IC, chế độ chuyển đổi hoặc cấu hình đo |
| [led_controller.cpp](../firmware/src/app/led_controller.cpp) | Lịch chuyển kênh, thời điểm lấy mẫu và xử lý lỗi chân | Thay đổi chế độ LED |
| [acquisition.cpp](../firmware/src/app/acquisition.cpp) | Quét thiết bị, đo nền, đo từng nhánh, ghép cặp A0/A1 và thống kê | Thay đổi trình tự đo hoặc số mẫu |
| [commands.cpp](../firmware/src/app/commands.cpp) | Nhận `Command`, gọi phép đo, trả `Reply` có trạng thái, thời gian và mã lỗi | Thêm hành vi cho lệnh |
| [protocol](../firmware/src/protocol/) | Ánh xạ lệnh văn bản và xuất mỗi phản hồi thành một dòng JSON | Đổi giao thức USB hoặc thêm trường |
| [main.cpp](../firmware/src/main.cpp) | Khởi tạo và điều phối vòng lặp | Đổi thứ tự phục vụ lệnh, cập nhật trạng thái và phát mẫu |

Các tệp khai báo nằm trong [firmware/include](../firmware/include/) với cùng cấu trúc thư mục. Mã trong `app/` và `drivers/` không cần header của Arduino, Wire hay ArduinoJson. Phần ứng dụng dùng cấu trúc dữ liệu kích thước cố định. Lớp giao thức dùng ArduinoJson và kiểm tra tình trạng tràn trước khi xuất.

## Trạng thái và thời gian

| Trạng thái | Hai LED NIR | Lịch OPT101 |
| --- | --- | --- |
| `Idle` | Tắt sau khởi động | Không tự đọc |
| `Running` | J8 và J9 thay phiên, mỗi nhánh 30 giây | Mẫu đầu sau 20 ms, sau đó mỗi 1.000 ms |
| `Watching` | Tắt cả hai | Đọc nền mỗi 1.000 ms |
| `Stopped` | Tắt theo lệnh `Stop` | Không tự đọc |
| `Fault` | Ra lệnh tắt cả hai, báo mức chân đọc lại | Dừng lịch |

- `Start` bắt đầu từ J8. Lặp lại lệnh trong khi chạy giữ nguyên thời điểm đổi pha. `optwatch` chuyển sang theo dõi nền. `Stop` vẫn xử lý được khi bus khởi tạo thất bại.
- HAL đặt cả hai đầu ra active-low về HIGH và đọc lại mức chân trước khi bật kênh tiếp theo. Nếu mức chân sai, firmware trả `led_gpio_readback` và bỏ khung đo lỗi. Trạng thái GPIO chỉ xác nhận mức tại MCU.
- Bộ đếm mili giây dùng số nguyên 32 bit không dấu. Khi trễ lịch, bộ điều khiển bỏ qua mốc cũ để tránh phát dồn mẫu. Mỗi lượt xử lý tối đa 64 byte nhận và một lệnh hoàn chỉnh, rồi cập nhật LED. Nếu `Stop` là lệnh hoàn chỉnh đầu hàng đợi ngay biên pha, LED tiếp theo sẽ không bật.
- Các phép đo đơn vẫn chạy đồng bộ. `ads1115` lấy 100 mẫu A0 và hai mẫu kiểm tra, `measure` có khoảng chờ ánh sáng nền 120 ms. Lệnh tiếp theo chỉ được xử lý sau khi lệnh hiện tại kết thúc. Chưa đo độ trễ trên thiết bị thật.

## Quy ước dữ liệu

`opt101`, `optmeasure`, `optavg` và `ads1115` dùng dải ±4,096 V. `measure` dùng ±2,048 V để thu cặp A0 và A1 theo thứ tự nền, J8 rồi J9. A1 là tín hiệu tham chiếu điện. Dữ liệu của hai nhánh chưa đủ đầu vào AU ba bước sóng cho [nghiên cứu trên máy tính](../ml/README.md).

Xem [hướng dẫn Serial](../firmware/README.md) để đối chiếu lệnh, [kiểm thử](TESTING.md) để chạy mô phỏng và [hồ sơ phần cứng](hardware/HARDWARE.md) để kiểm tra cấu hình đấu dây.
