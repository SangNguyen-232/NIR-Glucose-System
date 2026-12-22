# Kiến trúc firmware

## Phân tầng và đường đi của lệnh

```mermaid
flowchart LR
    USB["USB CDC"] <--> Main["main.cpp"]
    Main <--> Protocol["protocol · ASCII và JSON"]
    Main <--> App["app · lệnh và trạng thái"]
    Main --> BSP["bsp · khởi động bo"]
    App --> Services["services · tích lũy thống kê"]
    App --> Drivers["drivers · ADS1115, TMP117, TSL2591"]
    App --> HAL["hal · GPIO, Wire, thời gian"]
    Drivers --> HAL
    BSP --> Config["config · chân, bus, tham số"]
    HAL --> Config
    Drivers --> Config
    App --> Config
```

[main.cpp](../firmware/src/main.cpp) sở hữu cổng Serial. Lúc khởi động, mã cấu hình hai chân điều khiển ở HIGH, khởi tạo I²C, yêu cầu tắt NeoPixel trên GPIO45 và tạo ba xung báo trên GPIO48. `boot_blinks` đếm các cặp mức đọc lại khớp trong [startup.cpp](../firmware/src/bsp/startup.cpp). Chương trình chờ lệnh trước khi lấy mẫu.

| Tầng | Thành phần | Trách nhiệm |
| --- | --- | --- |
| `config` | [yolo_uno.h](../firmware/include/config/yolo_uno.h), [app_config.h](../firmware/include/config/app_config.h) | Ánh xạ chân, tốc độ/địa chỉ bus, tham số định thời, số mẫu và ràng buộc biên dịch (`static_assert`). |
| `bsp` | [startup.h](../firmware/include/bsp/startup.h), [startup.cpp](../firmware/src/bsp/startup.cpp) | Khởi tạo ngoại vi đặc thù bo mạch lúc khởi động (tắt NeoPixel, nháy LED trạng thái). |
| `hal` | [hal](../firmware/src/hal/) | Trừu tượng hóa I²C (`Wire`), điều khiển/đọc lại GPIO LED và đồng hồ hệ thống. |
| `drivers` | [drivers](../firmware/src/drivers/) | Kiểm tra cấu hình và đọc ADS1115; kiểm tra ID và đọc cảm biến tùy chọn TMP117, TSL2591. |
| `services` | [samples.h](../firmware/include/services/samples.h) | Quy đổi điện áp và bộ tích lũy thống kê 64 bit (trung bình, min, max, độ lệch chuẩn mẫu). |
| `protocol` | [serial_command_buffer.h](../firmware/include/protocol/serial_command_buffer.h), [serial_protocol.cpp](../firmware/src/protocol/serial_protocol.cpp) | Đệm dòng ASCII, phân tích tên lệnh, mã hóa JSON từ `Reply`. Không truy cập GPIO hoặc I²C. |
| `app` | [commands.cpp](../firmware/src/app/commands.cpp), [led_controller.cpp](../firmware/src/app/led_controller.cpp), [acquisition.cpp](../firmware/src/app/acquisition.cpp), [schedule.h](../firmware/include/app/schedule.h) | Điều phối lệnh, máy trạng thái lịch LED, thu đơn/quét bus/thu theo nhóm mẫu. |

## Vòng lặp và trạng thái

Mỗi lượt nhận tối đa 64 byte và xử lý tối đa một lệnh hoàn chỉnh trước khi phục vụ tác vụ thu. Khi giao diện USB báo ngắt kết nối, firmware bỏ dòng nhập dở, xả số byte đang chờ, hủy tác vụ và yêu cầu tắt đầu ra. Việc đóng cửa sổ Monitor có thể không làm USB báo ngắt. Dùng `Stop` và kiểm tra phản hồi trước khi đóng.

| Trạng thái lịch | Đầu ra và điều kiện đổi trạng thái |
| --- | --- |
| `Idle` | Hai chân HIGH sau khởi tạo thành công. |
| `Running` | `Start` kiểm tra ADC trước khi bật kênh 1. Mỗi kênh có lịch 30.000 ms. Tắt cả hai và đọc lại trước khi chuyển kênh. Hết kênh 2 chuyển sang `Stopped`. |
| `Watching` | `optwatch` đưa cả hai chân về HIGH, lên lịch đọc nền. |
| `Stopped` | Dừng lịch bằng `Stop`, khi hết một lượt hoặc khi phải hủy lịch. Có thể bắt đầu lại sau khi kiểm tra nguyên nhân. |
| `Fault` | Sai mức chân. Yêu cầu HIGH cả hai, ngừng thu. Chỉ `Stop` với lần đọc lại thành công mới xóa trạng thái lỗi trong phiên. |

Lặp lại lệnh chọn cùng chế độ giữ nguyên lịch. Bộ đếm 32 bit tính khoảng thời gian bằng phép trừ không dấu. Sau khi đổi trạng thái chiếu, mẫu định kỳ đầu tiên có lịch sau 20 ms. Các mốc sau cách nhau 1.000 ms. Nếu vòng lặp trễ, bỏ các mốc đã lỡ. Các giá trị này là tham số phần mềm, chưa đo jitter hoặc thời gian xác lập thực.

## Thu theo nhóm

`optmeasure`, `optavg` và `ads1115` chỉ khởi chạy từ `Idle` hoặc `Stopped`. Trong thời gian này tác vụ thu giữ quyền điều khiển GPIO. Lịch định kỳ tạm không hoạt động.

1. Lưu lệnh và mốc bắt đầu. Chờ đủ thời gian theo cấu hình cho nền.
2. Mỗi lượt xử lý nhóm thực hiện tối đa một chuyển đổi đồng bộ. Đối chiếu GPIO trước và sau lần đọc. [Bộ tích lũy](../firmware/include/services/samples.h) dùng tổng và tổng bình phương 64 bit, không lưu dãy mẫu.
3. Cuối mỗi nhóm, yêu cầu cả hai chân HIGH. Trước khi bật kênh kế tiếp, trả điều khiển cho vòng lặp USB. `Stop` hủy khung và chỉ trả trạng thái dừng. Các lệnh khác trong lúc thu nhận `capture_busy`.
4. Chỉ xuất dữ liệu khi hoàn tất toàn bộ và xác nhận mức chân. Nếu thất bại, trả lỗi, bỏ kết quả từng phần. Bộ mã hóa kiểm tra tràn bộ nhớ ArduinoJson trước khi gửi.

`Stop` chờ lượt xử lý Serial kế tiếp. Một giao dịch I²C, một chuyển đổi hoặc một lần ghi USB đang diễn ra có thể trì hoãn phản hồi. Chưa có số đo độ trễ trên thiết bị.

## Cảm biến tùy chọn

Hai lệnh chỉ chạy từ `Idle` hoặc `Stopped` khi không có tác vụ thu. Mỗi driver kiểm tra ID trước khi đo. Các lệnh thu OPT101 hoạt động độc lập với cả hai cảm biến.

- Với [TMP117](https://www.ti.com/lit/ds/symlink/tmp117.pdf), firmware đọc thanh ghi nhiệt độ và trả lỗi `tmp117_not_ready` nếu thanh ghi vẫn giữ giá trị khởi động `0x8000`. Firmware giải mã các giá trị còn lại thành số nguyên có dấu 16 bit rồi chia cho 128 để lấy °C.
- [TSL2591](https://cdn-shop.adafruit.com/datasheets/TSL25911_Datasheet_EN_v1.pdf) tích phân với độ khuếch đại thấp trong 100 ms danh định. Vòng lặp vẫn nhận `Stop` trong khi chờ. Sau 120 ms, firmware kiểm tra bit AVALID rồi đọc liền bốn byte của CH0 và CH1 nếu dữ liệu hợp lệ. Firmware yêu cầu tắt cảm biến khi kết thúc, kể cả khi đọc lỗi hoặc hủy giữa chừng.

## Giao diện ADC

[Quy tắc thanh ghi](../firmware/include/drivers/ads1115_format.h) dùng cấu hình single-shot, PGA ±4,096 V, 128 SPS. Theo [TI ADS1115, mục 8.1.3](https://www.ti.com/lit/ds/symlink/ads1115.pdf), bit OS dùng để kích hoạt và kiểm tra trạng thái. Chương trình chấp nhận cấu hình reset `0x8583` hoặc các từ `0xC383`, `0xE383`, `0xF383` tương ứng AIN0, AIN2, AIN3 khi ADC sẵn sàng. Với cấu hình cũ `0xC380`, yêu cầu thêm hai ngưỡng `0x0000` và `0x8000`. Đây là điều kiện tương thích của trình điều khiển. ACK và thanh ghi phù hợp chưa đủ chứng minh danh tính linh kiện.

Wire được đặt timeout 20 ms. Vòng thăm dò trạng thái có giới hạn 25 ms tính sau lệnh ghi CONFIG. Từng giao dịch có thể kéo dài qua mốc kiểm tra, nên không lấy 25 ms làm giới hạn cho cả lệnh. Đọc kết quả chỉ sau khi CONFIG khớp và OS báo sẵn sàng. Xem [danh mục lệnh và lỗi](../firmware/README.md).
