# Điều khiển Serial cho Yolo UNO

Mở [PlatformIO Serial Monitor](../docs/GUIDE.md) ở **115200 baud**. Khi khởi động, firmware tắt hai LED và chưa lấy mẫu. Mỗi lần mở hoặc kết nối lại, Monitor tự gửi `Stop` một lần. Thao tác này dừng cả phiên đo đang chạy nếu có. Khi bo xác nhận đã dừng, Monitor hiện một dòng.

```text
LED 1: OFF, LED 2: OFF | OPT: OFF | TLS: OFF
```

Gõ một lệnh rồi nhấn Enter. Không phân biệt chữ hoa, chữ thường. Sau mỗi lệnh và khi chuyển LED, Monitor cập nhật bốn trạng thái. Nhãn `TLS` hiển thị trạng thái đọc TSL2591. Dùng `TSL` khi nhập lệnh. Kiểm tra [dây và nguồn](../docs/hardware/HARDWARE.md) trước khi bật LED.

| Phạm vi | Bắt đầu | Dừng | Hoạt động |
| --- | --- | --- | --- |
| Toàn bộ | `Start` | `Stop` | Chạy luân phiên hai LED liên tục và đọc cả hai cảm biến. `Stop` hủy mọi tác vụ và tắt hai LED. |
| Hai LED | `Start LED` | `Stop LED` | LED 1 sáng 30 giây, sau đó LED 2 sáng 30 giây. Lặp lại từ LED 1 cho đến khi dừng. Có thể thử khi chưa cắm cảm biến. |
| OPT101 + ADS1115 | `Start OPT` | `Stop OPT` | Đọc AIN0 mỗi giây, gửi mã ADC và điện áp. |
| TSL2591 | `Start TSL` | `Stop TSL` | Đọc CH0 và CH1 mỗi giây, báo bão hòa nếu có. |

**Mỗi lệnh riêng chỉ đổi nhóm được chọn.** Với cả `Start` và `Start LED`, LED 1 bật ở các mốc 0, 60, 120 giây và LED 2 bật ở các mốc 30, 90, 150 giây. Gửi lại lệnh đang chạy giữ nguyên lịch. `Stop LED` tắt cả hai LED và các cảm biến đang chạy tiếp tục đọc nền.

## Thử từng phần

1. Mở Monitor và chờ cả bốn mục hiện OFF.
2. Gửi `Start OPT` rồi `Start TSL` để xem hai cảm biến khi tắt LED.
3. Gửi `Start LED` để so sánh số đo khi chiếu sáng. Sau khi thấy LED 1 bật lại ở giây thứ 60, gửi `Stop LED` để trở về nền.
4. Gửi `Stop OPT` để chỉ xem TSL2591. Cuối cùng gửi `Stop` và chờ cả bốn giá trị về OFF trước khi đóng Monitor.

Ví dụ sau khi dừng riêng hai LED, cả hai cảm biến vẫn hoạt động.

```text
LED 1: OFF, LED 2: OFF | OPT: ON | TLS: ON
```

## Khi cả bốn mục tự chuyển OFF

Mốc `[... ms]` tính từ khi bo khởi động. Hãy tính 30 giây từ khi LED 1 bật để xác định lúc chuyển sang LED 2. Nếu cả bốn mục tắt trước mốc đó, xem các dòng ngay trước OFF.

| Thông báo | Cách kiểm tra |
| --- | --- |
| `Đã dừng đo vì USB CDC mất kết nối` | Bo thấy USB CDC không sẵn sàng liên tục ít nhất 1.000 ms. `usb_stop_ms` ghi thời điểm yêu cầu dừng. `uptime_ms` ghi lúc báo trạng thái. Kiểm tra cáp và kết nối USB với máy ảo nếu có. Giữ lại JSON nếu thấy `usb_stop_error`. |
| `Bo khởi động lại` | Đọc `reset_reason` trong bản ghi trạng thái đầu tiên sau khởi động. Nếu là `brownout`, kiểm tra nguồn. Nếu là `panic` hoặc có `watchdog`, lưu thêm log khởi động. |
| `Monitor đã kết nối lại và tự gửi Stop` | PlatformIO đã mở lại cổng trong khi trạng thái trước đó còn nhóm đang chạy. Cửa sổ Monitor có thể vẫn mở. |

Để tách lỗi kết nối khỏi việc bật LED, dùng `Start OPT` và `Start TSL` trong 65 giây, rồi gửi `Stop`. Khi đã kiểm tra nhánh LED, thử `Start` trong cùng khoảng thời gian. Lịch bình thường đi từ LED 1 sang LED 2 rồi về LED 1, hai nhóm cảm biến vẫn ON. Gửi `Stop` khi kết thúc. Firmware không tự bật lại sau khi đã dừng vì mất kết nối.

## Đọc kết quả và tìm lỗi

- [Bộ lọc Monitor](monitor/filter_led_status.py) hiển thị số đo và lỗi ở các dòng riêng. Khi đọc trực tiếp qua USB, dữ liệu vẫn là JSON. OFF ở mục OPT hoặc TLS nghĩa là đã dừng lấy mẫu. Các mô-đun vẫn được cấp nguồn.
- Sau lệnh hợp lệ và khi đổi pha, phản hồi JSON `led_test` có `led1`, `led2`, `opt_running` và `tsl_running`. `state`, `phase` và `all_off` chỉ phản ánh lịch LED và mức chân GPIO18, GPIO21. `ON` của cảm biến cho biết firmware đang theo dõi.
- Mỗi dòng `opt101` có `raw` và `voltage_v`. Mỗi dòng `tsl2591` có `ambient_ch0`, `ambient_ch1` và `saturated`. Hai cảm biến gửi dòng riêng, cùng ghi mức LED và mốc xử lý `uptime_ms`. CH0 thu cả ánh sáng khả kiến và hồng ngoại. CH1 thu hồng ngoại. Ở thời gian tích phân 100 ms, firmware báo bão hòa từ [36.863 mã](https://look.ams-osram.com/m/c901de8e97608f8/original/TSL2591-DS000338.pdf#page=17).
- `Start` kiểm tra ADS1115 trước khi bật LED và đọc thêm TMP117 một lần nếu có. Nếu thiếu ADS1115, firmware giữ LED tắt và vẫn thử TSL2591. Nếu thiếu TSL2591, LED và OPT vẫn có thể chạy. Đọc trạng thái từng nhóm trên dòng báo lỗi.
- Lỗi đọc ADC trong khi chiếu làm dừng OPT và tắt LED. Lỗi TSL2591 chỉ dừng nhóm TSL. `tsl2591_disable` cho biết chưa xác nhận tắt cảm biến. Kiểm tra I²C rồi gửi lại `Stop TSL` hoặc `Stop`.
- `led_gpio_readback` dừng cả ba nhóm. Kiểm tra chân LED rồi gửi `Stop` để xác nhận đã tắt. `unknown_command` báo cú pháp không hợp lệ. Xem [chi tiết hoạt động](../docs/ARCHITECTURE.md).
