# Kiến trúc firmware

## Phân tầng và đường đi của lệnh

```mermaid
flowchart LR
    USB["USB CDC"] <--> Main["main.cpp"]
    Main <--> Protocol["protocol · ASCII và JSON"]
    Main <--> App["app · lệnh và trạng thái"]
    Main --> BSP["bsp · khởi động bo"]
    App --> Services["services · quy đổi điện áp"]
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
| `drivers` | [drivers](../firmware/src/drivers/) | Kiểm tra cấu hình và đọc ADS1115, kiểm tra ID và đọc cảm biến tùy chọn TMP117, TSL2591. |
| `services` | [samples.h](../firmware/include/services/samples.h) | Quy đổi điện áp và bộ quy đổi điện áp 64 bit (trung bình, min, max, độ lệch chuẩn mẫu). |
| `protocol` | [serial_command_buffer.h](../firmware/include/protocol/serial_command_buffer.h), [serial_link.h](../firmware/include/protocol/serial_link.h), [serial_protocol.cpp](../firmware/src/protocol/serial_protocol.cpp) | Đệm dòng ASCII, lọc nhiễu ngắt kết nối USB CDC, phân tích tên lệnh, mã hóa JSON từ `Reply`. Không truy cập GPIO hoặc I²C. |
| `app` | [commands.cpp](../firmware/src/app/commands.cpp), [led_controller.cpp](../firmware/src/app/led_controller.cpp), [acquisition.cpp](../firmware/src/app/acquisition.cpp), [schedule.h](../firmware/include/app/schedule.h) | Điều phối lệnh, máy trạng thái lịch LED, định thời độc lập cho hai cảm biến. |

## Vòng lặp và trạng thái

Khi USB CDC sẵn sàng, firmware gửi trạng thái một lần nếu chưa có dữ liệu chờ xử lý. [Bộ lọc PlatformIO](../firmware/monitor/filter_led_status.py) gửi `Stop` mỗi lần mở cổng để bắt đầu từ trạng thái tắt, kể cả khi mở sau lúc khởi động. Nếu bản tin khởi động và phản hồi tự động trùng nhau, Monitor chỉ hiện một dòng. Mỗi lệnh người dùng nhập vẫn có phản hồi riêng.

Mỗi lượt nhận tối đa 64 byte và xử lý tối đa một lệnh hoàn chỉnh trước khi phục vụ tác vụ thu. Trong một phiên đang kết nối, [SerialLink](../firmware/include/protocol/serial_link.h) kiểm tra `isPlugged()` trước khi đọc cờ CDC. Nếu tạm thiếu khung USB (SOF), chương trình bắt đầu tính thời gian gián đoạn và bỏ qua phép chuyển `Serial` sang `bool` vì [HWCDC của Arduino-ESP32 2.0.17](https://github.com/espressif/arduino-esp32/blob/2.0.17/cores/esp32/HWCDC.cpp#L168-L197) có thể xóa cờ kết nối khi ấy. Khi khung USB trở lại, chương trình vẫn kiểm tra trạng thái CDC.

Nếu USB CDC tiếp tục báo mất kết nối trong `usbDisconnectGraceMs` (1.000 ms), firmware bỏ dòng nhập dở, xả các byte đang chờ và dừng các nhóm đang chạy. Bản ghi `led_test` tiếp theo mang mốc `usb_stop_ms` nếu có tác vụ bị dừng và `usb_stop_error` nếu thao tác dừng gặp lỗi. Bản ghi trạng thái đầu tiên sau khởi động mang `reset_reason` từ [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/system.html#reset-reason). Việc đóng cửa sổ Monitor có thể không làm USB báo ngắt ngay. Dùng `Stop` và kiểm tra phản hồi trước khi đóng.

## Điều khiển theo nhóm

`Start` và `Stop` điều khiển cả ba nhóm. Đối số `LED`, `OPT` hoặc `TSL` giới hạn lệnh vào một nhóm. Nếu tên nhóm sai hoặc có thêm đối số, firmware trả `unknown_command` và giữ nguyên trạng thái. Mỗi phản hồi hợp lệ ghi mức hai chân LED, `opt_running` và `tsl_running`. Xem [bảng lệnh](../firmware/README.md).

| Nhóm | Bắt đầu | Dừng |
| --- | --- | --- |
| LED | `Start LED` chạy luân phiên GPIO18 và GPIO21 liên tục, mỗi kênh 30.000 ms, không cần I²C. Tắt cả hai và đọc lại trước khi chuyển kênh. | `Stop LED` đưa hai chân lên HIGH. Các cảm biến tiếp tục nếu đang chạy. |
| OPT | `Start OPT` kiểm tra ADS1115 tại `0x49`, chờ 20 ms rồi đọc AIN0 định kỳ. | `Stop OPT` chỉ hủy lịch đọc. Lỗi chuyển đổi ngoài dự kiến còn làm tắt LED. |
| TSL | `Start TSL` kiểm tra ID tại `0x29` rồi bắt đầu tích phân. | `Stop TSL` hủy lịch và yêu cầu tắt cảm biến nếu đang tích phân. Nếu tắt thất bại, có thể gửi lại lệnh dừng. |

`Start` kiểm tra lại ADC trước khi bật LED, kể cả khi OPT đã chạy. Nếu lỗi ADC, firmware dừng OPT và LED nhưng vẫn thử TSL. Nếu chỉ có lỗi TSL, LED và OPT có thể chạy tiếp. Nếu cả hai cảm biến báo lỗi, JSON có `error` và `tsl_error`. Lệnh chung cũng đọc TMP117 một lần nếu có phản hồi ở `0x48`.

Lịch LED có bốn trạng thái `Idle`, `Running`, `Stopped` và `Fault`. Trong `Running`, cả `Start` và `Start LED` dùng chung lịch. Hết pha 2, firmware chuyển thẳng về pha 1. Trường `cycles=0` trong bản ghi `led_test` biểu thị số vòng không giới hạn. Lỗi đọc lại GPIO dừng cả ba nhóm. `Stop` hoặc `Stop LED` chỉ xóa lỗi sau khi xác nhận cả hai chân HIGH. Khi có lỗi riêng trên I²C, kiểm tra trạng thái từng nhóm trong bản ghi.

## Định thời thu

[Hai lịch lấy mẫu](../firmware/src/app/acquisition.cpp) dùng chu kỳ `sampleIntervalMs` (1.000 ms). Bộ đếm 32 bit dùng phép trừ không dấu để xử lý khi tràn `millis()`. Vòng lặp bỏ các mốc đã lỡ. Gửi lại lệnh cho nhóm đang chạy giữ nguyên lịch. `Stop` có thể được xử lý trong thời gian TSL2591 tích phân. Một giao dịch I²C, một phép chuyển đổi ADC hoặc lần ghi USB có thể trì hoãn phản hồi.

Khi đổi pha LED, firmware đặt lại mốc đọc OPT sau 20 ms và bắt đầu lại phép đo TSL nếu nhóm đó đang chạy. Firmware bỏ kết quả đo dở để tránh trộn ánh sáng của hai pha. Mỗi cảm biến gửi một dòng riêng kèm trạng thái LED tại thời điểm đọc. Hai dòng cùng pha có thể có mốc thời gian khác nhau. Chưa đo độ trễ, thời gian xác lập hoặc đáp ứng quang trên bo.

## Cảm biến tùy chọn

- Với [TMP117](https://www.ti.com/lit/ds/symlink/tmp117.pdf), firmware đọc thanh ghi nhiệt độ và trả lỗi `tmp117_not_ready` nếu thanh ghi vẫn giữ giá trị khởi động `0x8000`. Firmware giải mã các giá trị còn lại thành số nguyên có dấu 16 bit rồi chia cho 128 để lấy °C.
- Với [TSL2591](https://look.ams-osram.com/m/c901de8e97608f8/original/TSL2591-DS000338.pdf), [driver J7](../firmware/src/drivers/tsl2591.cpp) kiểm tra ID `0x50` ở địa chỉ `0x29` rồi bắt đầu tích phân ở độ khuếch đại thấp trong 100 ms danh định. Sau 120 ms, driver kiểm tra bit AVALID. Nếu chưa sẵn sàng, driver hẹn kiểm tra lại sau 10 ms cho tới mốc 200 ms. Vòng lặp vẫn xử lý USB giữa các lần kiểm tra. Khi AVALID lên 1, driver đọc liền bốn byte của CH0 và CH1. Firmware yêu cầu tắt cảm biến sau mỗi lần đo, kể cả khi đọc lỗi hoặc hủy giữa chừng.

## Giao diện ADC

[Quy tắc thanh ghi](../firmware/include/drivers/ads1115_format.h) dùng cấu hình single-shot, PGA ±4,096 V, 128 SPS. Theo [TI ADS1115, mục 8.1.3](https://www.ti.com/lit/ds/symlink/ads1115.pdf), bit OS dùng để kích hoạt và kiểm tra trạng thái. Chương trình chấp nhận cấu hình reset `0x8583` hoặc các từ `0xC383`, `0xE383`, `0xF383` tương ứng AIN0, AIN2, AIN3 khi ADC sẵn sàng. Với cấu hình cũ `0xC380`, yêu cầu thêm hai ngưỡng `0x0000` và `0x8000`. Đây là điều kiện tương thích của trình điều khiển. ACK và thanh ghi phù hợp chưa đủ chứng minh danh tính linh kiện.

Wire được đặt timeout 20 ms. Vòng thăm dò trạng thái có giới hạn 25 ms tính sau lệnh ghi CONFIG. Từng giao dịch có thể kéo dài qua mốc kiểm tra, nên không lấy 25 ms làm giới hạn cho cả lệnh. Đọc kết quả chỉ sau khi CONFIG khớp và OS báo sẵn sàng. Xem [danh mục lệnh và lỗi](../firmware/README.md).
