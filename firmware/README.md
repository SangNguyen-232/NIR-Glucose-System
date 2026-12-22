# Giao thức điều khiển và thu mẫu

Firmware `yolo_uno` điều khiển hai GPIO tác động mức thấp. AIN0 của ADS1115 là đường đọc chung cho nền và hai kênh. Xem [chân và đầu nối](../docs/hardware/HARDWARE.md), [cấu hình biên dịch](../platformio.ini) và [cách mở Monitor](../docs/GUIDE.md). Chưa có phép đo kiểm chứng trên PCB.

## Trước khi thu

1. Xác nhận đúng bo, nguồn, điện trở kéo lên I²C, chân J1 và thứ tự hai dây J2. Đối chiếu `led_gpio` với dây thực. Chỉ bật nhánh LED sau khi xác nhận linh kiện và điều kiện vận hành. Nhánh J10 nằm ngoài phạm vi điều khiển.
2. Dùng USB Serial, 115200 baud, kết thúc bằng LF. Mỗi dòng là một lệnh ASCII, tối đa 15 ký tự sau khi bỏ khoảng trắng đầu dòng. Không phân biệt hoa thường. CR hoặc LF kết thúc lệnh, dòng trống được bỏ qua. Khi tràn hoặc có byte không hợp lệ, bộ đệm bỏ đến hết dòng.
3. Gửi `Stop`, chờ trạng thái `stopped` và `all_off=true`. Gửi `scan`, `status`, `adsregs`. Kiểm tra địa chỉ `0x49` cùng các thanh ghi trước khi yêu cầu `opt101`. ACK chỉ xác nhận có thiết bị phản hồi.
4. Gửi từng lệnh và chờ phản hồi. Có thể gửi `Stop` trong lúc thu để hủy. Trước khi đóng cổng, luôn gửi `Stop` và kiểm tra trạng thái. Ngắt chương trình trên máy không bảo đảm firmware phát hiện mất kết nối.

## Lệnh và phản hồi

| Lệnh | `type` khi thành công | Hoạt động |
| --- | --- | --- |
| `ledstatus` | `led_test` | Đọc trạng thái lịch, pha và mức hai đầu ra. |
| `Stop` | `led_test` | Hủy nhóm mẫu, hủy lần đo TSL2591 hoặc dừng lịch, yêu cầu HIGH trên cả hai chân. Vẫn xử lý được nếu khởi tạo I²C thất bại. |
| `scan` | `i2c_scan` | Khi cả hai chân HIGH, dò `0x29` và `0x48` đến `0x4B`. Trả `addresses`, mức SDA, SCL và cấu hình chân. |
| `status` | `status` | Đọc GPIO, `led_gpio`, `sda_gpio`, `scl_gpio`, `boot_blinks` và `ads1115_ack`. |
| `adsregs` | `ads_regs` | Đọc CONFIG hai lần với repeated START và một lần với STOP. Trả `config`, `config_repeat`, `config_stop`, `lo_thresh`, `hi_thresh`. |
| `opt101` | `opt101` | Đọc một mã AIN0 ở trạng thái điều khiển hiện tại. |
| `optwatch` | `led_test` rồi `opt101` | Theo dõi nền, hai chân HIGH. Đọc định kỳ đến khi đổi chế độ, dừng hoặc gặp lỗi. |
| `Start` hoặc `ledtest` | `led_test` rồi `opt101` | Chạy **một lượt** qua hai kênh. Mỗi pha đặt lịch 30 s, hết pha 2 tự dừng. |
| `optmeasure` | `opt_measure` | Một lần chuyển đổi AIN0 cho mỗi trạng thái nền, kênh 1, kênh 2. |
| `optavg` | `opt_avg` | Cùng trình tự với 8 lần đọc mỗi trạng thái, tổng cộng 24. |
| `ads1115` | `ads1115` | Hai chân HIGH. Thống kê 100 mã AIN0 và đọc riêng AIN2, AIN3, tổng cộng 102 lần chuyển đổi. |
| `tmp117` | `tmp117` | Đọc nhiệt độ gần nhất của cảm biến tại J6 (`0x48`), trả `temperature_c` theo °C. |
| `tsl2591` | `tsl2591` | Đo ánh sáng môi trường tại J7 (`0x29`) khi cả hai LED tắt. Trả `ambient_ch0`, `ambient_ch1` và `all_off`. |

Hai lệnh cảm biến chỉ chạy ở trạng thái `idle` hoặc `stopped`. Mỗi lệnh kiểm tra ID của cảm biến tương ứng. Có thể lắp từng cảm biến riêng. Lệnh `status` và các lệnh thu NIR không yêu cầu hai cảm biến này.

Với hai chế độ định kỳ, mốc đọc đầu sau 20 ms, các mốc sau cách nhau 1.000 ms. Gửi lại lệnh đang chạy giữ nguyên lịch. Mốc bị lỡ được bỏ qua. Với hai lệnh thu theo kênh, firmware chờ 20 ms ở đầu mỗi trạng thái. Đây là thời gian được lập trình. Chưa có dữ liệu xác lập điện hoặc quang để đánh giá khoảng chờ.

## Đọc bản ghi

Firmware gửi mỗi đối tượng JSON trên một dòng. [Bộ lọc PlatformIO](monitor/filter_led_status.py) tự gửi `ledstatus` khi mở Monitor, rút gọn một số bản ghi hợp lệ và giữ nguyên dòng lỗi. Giữ thứ tự `led_status, send_on_enter`. Khi ghi dữ liệu gốc, dùng trình đọc không biến đổi dòng.

- Kiểm tra `error` trước khi dùng bất kỳ số đo nào. Phản hồi lỗi có thể không có `type`. Không gán 0 cho trường bị thiếu.
- `uptime_ms` là mốc xử lý lệnh theo bộ đếm 32 bit của MCU. Với lệnh thu nhóm, mốc này ghi lúc bắt đầu. Bản ghi không chứa thời điểm riêng cho từng mẫu.
- Trong `led_test` và `opt101`, `led1` và `led2` là trạng thái logic đọc tại MCU. ON ứng với LOW. `all_off` chỉ xét GPIO18 và GPIO21. `phase` bằng 0 khi không kích kênh, bằng 1 hoặc 2 khi chạy. `active_gpio` bằng −1 nếu không chọn kênh. `gpio_ok` phản ánh trạng thái lỗi của bộ điều khiển.
- `raw` là mã có dấu 16 bit. `voltage_v` bằng mã nhân 0,000125 V hoặc bằng mã trung bình nhân cùng hệ số. Dải ±4,096 V của PGA xác định hệ số quy đổi. Kiểm tra giới hạn điện áp ở chân theo [tài liệu ADS1115, bảng 7-1](https://www.ti.com/lit/ds/symlink/ads1115.pdf) và nguồn thực tế.
- Trong `opt_measure` và `opt_avg`, `dark`, `led1`, `led2` là ba nhóm dữ liệu theo thứ tự thu. `dark` có thể chứa ánh sáng ngoài. `delta_v` bằng điện áp kênh trừ điện áp nền, giữ dấu. Thứ tự GPIO nằm trong `led_gpio`.
- Nhóm thống kê có `mean_raw`, `min_raw`, `max_raw`, `stddev_raw` và `voltage_v`. Độ lệch chuẩn mẫu dùng mẫu số N − 1. Trong `ads1115`, `a0` chứa thống kê, còn `a2_raw` và `a3_raw` là hai mã đơn. Không dùng hai mã này để hiệu chỉnh AIN0.
- `temperature_c` là nhiệt độ của chip TMP117. Hai lệnh liên tiếp có thể đọc cùng một lần chuyển đổi. Chưa có hiệu chuẩn để suy ra nhiệt độ mẫu.
- `ambient_ch0` là mã thô của kênh ánh sáng khả kiến và hồng ngoại, `ambient_ch1` là mã thô của kênh hồng ngoại. TSL2591 dùng độ khuếch đại thấp và thời gian tích phân danh định 100 ms. Firmware không quy đổi sang lux hoặc dùng các mã này để trừ nền OPT101.

## Khi lệnh không thành công

| Phản hồi | Xử lý |
| --- | --- |
| `unknown_command` | Kiểm tra ký tự, độ dài và dấu kết thúc dòng. |
| `led_test_busy`, `capture_busy` | Dừng lịch trước khi thu nhóm hoặc đọc cảm biến tùy chọn. Khi đang thu nhóm hoặc chờ TSL2591, chỉ `Stop` được xử lý. Lệnh dừng hủy khung, chỉ trả phản hồi dừng. |
| `led_settling` | Chưa qua mốc chờ đầu pha. Chờ bản ghi định kỳ hoặc yêu cầu đọc lại sau. |
| `led_gpio_readback` | Ngừng thu, kiểm tra GPIO và dây nối. Trạng thái `fault` được giữ cho tới khi `Stop` xác nhận cả hai chân HIGH. |
| `i2c_init`, `i2c_scl_low`, `i2c_sda_low`, `i2c_timeout`, `i2c_bus` | Kiểm tra nguồn, dây, mức nghỉ và kéo lên. Khởi động lại sau khi xử lý nguyên nhân nếu khởi tạo bus thất bại. |
| `ads1115_missing`, `ads1115_read`, `ads1115_write` | Kiểm tra phản hồi địa chỉ, byte truyền và thanh ghi. |
| `ads1115_busy`, `ads1115_config`, `ads1115_timeout` | Đối chiếu `adsregs` với [điều kiện của driver](../docs/ARCHITECTURE.md). Lệnh `opt101` có thể kèm `ads_config` khi cấu hình sai hoặc bận. |
| `ads1115_input`, `sample_count`, `json_memory` | Kiểm tra lựa chọn đầu vào, giới hạn bộ tích lũy hoặc bộ nhớ tạo JSON trong chương trình. Bỏ bản ghi lỗi. |
| `tmp117_missing`, `tsl2591_missing`, `tmp117_id`, `tsl2591_id` | Thiếu ACK hoặc sai ID. Kiểm tra mô-đun, đầu nối và địa chỉ bằng `scan`. Đặt ADD0 của TMP117 ở GND để tránh trùng địa chỉ ADS1115. |
| `tmp117_not_ready`, `tsl2591_not_ready` | Chưa có kết quả hợp lệ. Chờ rồi gửi lại lệnh. |
| `tmp117_read`, `tsl2591_read`, `tsl2591_write` | Giao dịch với thanh ghi thất bại. Kiểm tra nguồn và đường truyền I²C. |
| `tsl2591_disable` | Không xác nhận được lệnh tắt TSL2591. Kiểm tra bus và nguồn cảm biến dù `all_off` báo hai LED đã tắt. Khi phiên đo đã kết thúc, `Stop` không thử tắt lại cảm biến. Lệnh `tsl2591` tiếp theo sẽ thử tắt sau khi xác nhận ID và trước khi bắt đầu đo. |

Lỗi đọc ADC trong lúc chạy định kỳ sẽ dừng lịch. Lỗi `adsregs`, thiếu ACK khi hỏi `status` hoặc không thấy địa chỉ ADC khi `scan` trong `optwatch` cũng làm dừng lịch. `Stop` có thể được xử lý giữa hai chuyển đổi. Chưa xác định độ trễ dừng trên bo.

**Thay đổi cho chương trình đọc dữ liệu cũ** — `cycles` bằng 1, bỏ trường cảnh báo `over_2v` vì chưa có ngưỡng kiểm chứng. Chỉ những lệnh trong bảng được hỗ trợ. Firmware không gán bước sóng hay quy đổi sang độ hấp thụ hoặc nồng độ glucose.
