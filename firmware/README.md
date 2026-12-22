# Thu dữ liệu NIR với Yolo UNO ESP32-S3

Mở thư mục **Project_CE** trong PlatformIO. **Sau khi nạp, reset hoặc cấp nguồn, hai LED đều tắt.** Trong Serial Monitor, gõ `optwatch` để xem điện áp OPT101 và mã ADC **mỗi giây khi cả hai LED tắt**. Gõ `Start` để giữ nhịp đọc mỗi giây và bật xen kẽ hai LED, mỗi LED sáng 30 giây. Gõ `Stop` để ngừng đọc tự động và tắt cả hai LED. Lệnh `opt101` đọc thêm một mẫu tức thời. Nhấn Enter sau mỗi lệnh. Kiểm tra dòng và nhiệt độ từng nhánh trên mạch thật khi vận hành lâu dài. [Tránh nhìn trực tiếp vào LED hồng ngoại](https://ehs.lbl.gov/resource/light-emitting-diodes-leds/).

**Thử nhanh với hai LED, OPT101 và ADS1115** ở 115200 baud. Gửi từng lệnh và chờ phản hồi trước khi gửi tiếp.

1. Gõ `Stop`, rồi `scan`. Kiểm tra danh sách địa chỉ có `0x49`.
2. Che kín đầu thu J4 và gõ `ads1115` để [kiểm tra nền và độ lệch ADC](#kiểm-tra-ads1115-với-hai-led-tắt). Mở che, gõ `opt101` và so sánh điện áp với lúc che.
3. Giữ đầu thu cố định và gõ [`optavg` để đo nền và hai nhánh](#đo-hai-nhánh-với-opt101-và-ads1115). Mỗi trạng thái lấy 8 mẫu. Cả hai LED tắt khi đo xong.

Các lệnh trên chỉ cần U1 trên bus I²C. Có thể để trống J6, J7 và J11. Lệnh `measure` dành cho cấu hình có thêm các cảm biến đó.

## Đấu dây trước khi đo

Căn cứ vào `NIR_Glucose_System.kicad_sch` và `NIR_Glucose_System.kicad_pcb` trong thư mục thiết kế NIR. Đối chiếu tên D với [sơ đồ chân Yolo UNO của OhStem](https://ohstem.vn/wp-content/uploads/2023/12/pinout-mach-yolo-uno.png).

| Đầu nối trên mạch | Tín hiệu | Cấu hình mặc định |
| --- | --- | --- |
| J5 → 5V và GND trên Yolo UNO | Nguồn LED và mạch analog | J5.1 = 5V, J5.2 = GND chung |
| J1 → I2C4 (Grove đỏ) | SCL, SDA, 3V3, GND theo thứ tự 1–4 | SCL GPIO12, SDA GPIO11, 100 kHz |
| J2 → D10–D9 (Grove trắng) | J2.1 = LED1_EN → J8, 940 nm | D9 / GPIO18 |
| Cùng cáp J2 | J2.2 = LED2_EN → J9, 850 nm | D10 / GPIO21 |
| J3 | Không nối với Yolo UNO | Không điều khiển J10, không sử dụng D8 hay D7 |
| U1 | ADS1115, ADDR nối 3V3 | `0x49`, AIN0 nhận OPT101 ở J4, AIN1 nhận tham chiếu ở J11, AIN2 và AIN3 nối GND |
| J4 | OPT101, đường thu qua mẫu | 1 = 3V3, 2 = GND, 3 và 4 = OPT_OUT, 5 và 6 = GND |
| J6 (tùy chọn) | TMP117 ở giá cuvette | `0x48` |
| J7 (tùy chọn) | TSL2591 ở khe nắp | `0x29` |

### Cực LED tại J8 và J9

| LED theo KiCad | Anode (A+) | Cathode (K−) | Tín hiệu điều khiển |
| --- | --- | --- | --- |
| J8, 940 nm | J8.1, +5 V | J8.2, K-J8 qua Q1 và R1 | J2.1 |
| J9, 850 nm | J9.1, +5 V | J9.2, K-J9 qua Q2 và R2 | J2.2 |

Hai chân A+ chung đường +5 V từ J5.1. Mỗi chân K− đi qua một nhánh điều khiển dòng riêng. Giữ K-J8 và K-J9 tách biệt, không nối thẳng xuống GND hoặc GPIO. Sau lệnh `Start`, có thể kiểm tra dòng từng nhánh qua điện áp trên R1 và R2 (100 Ω mỗi điện trở). Xung điện áp trên hai điện trở phải xuất hiện xen kẽ.

**Kiểm tra khi đã ngắt nguồn.** Tài liệu `FIRMWARE.md` ở thư mục cha ghi J2.1 → GPIO21 và J2.2 → GPIO18, ngược với thứ tự trong mã LED hiện tại. Đo thông mạch J2.1 và J2.2 để xác nhận thứ tự dây. Chỉ khi hai chân lần lượt thông với D10 và D9 mới đổi `ledPins` thành `{21, 18}` trong [yolo_uno.h](include/board/yolo_uno.h) rồi biên dịch và nạp lại. J2 cần cả hai dây tín hiệu. J2.3 để hở, J2.4 nối GND. Lệnh `status` chỉ báo cấu hình đã nạp, không tự phát hiện thứ tự dây. Tên bước sóng trong bảng là nhãn thiết kế. Kiểm tra mã LED thực tế trước khi gán bước sóng cho số đo.

[I2C4](https://docs.ohstem.vn/en/latest/orc_bot/orc-bot/gioi-thieu.html) là tên cổng cắm trên Yolo UNO. Firmware dùng `Wire` với [SDA 11 và SCL 12](https://github.com/AITT-VN/orc_hub_arduino_examples/blob/main/variants/yolo_uno/pins_arduino.h). J1 cấp 3,3 V cho phần cảm biến. J5 nhận 5 V từ Yolo UNO. Địa chỉ U1 và J6 trên PCB đã đổi chỗ so với [Proposal](../docs/Proposal.md).

Q4 và Q5 đảo tín hiệu điều khiển. HIGH tắt LED, LOW bật LED. Khi J3 để hở, mạch dựa vào R23 (100 kΩ) kéo LED3_EN lên 3,3 V và Q6 để giữ nhánh J10 tắt. Nếu có lắp LED tại J10, kiểm tra trạng thái tắt trên mạch vì firmware không điều khiển nhánh này. Kiểm tra nguồn, mức tắt và dòng từng nhánh trước khi đo quang. Có thể kiểm tra I²C bằng `status` với J1 đã nối và J5 ngắt.

## Biên dịch trên Windows

Trong VS Code, mở thư mục `Project_CE` chứa [platformio.ini](../platformio.ini) và chọn **Terminal → New Terminal → PowerShell**. [yolo.ps1](yolo.ps1) tìm PlatformIO của VS Code tại `$HOME\.platformio\penv\Scripts\pio.exe`, sau đó mới tìm trên PATH. Có thể dùng Windows PowerShell 5.1 mà không cần WSL.

```powershell
.\firmware\yolo.ps1 build
.\firmware\yolo.ps1 ports
```

Lệnh `build` tạo `.pio\build\yolo_uno\firmware.bin`. Lệnh `ports` liệt kê cổng COM. Nếu mở thư mục cha `ĐACN`, chạy `Set-Location -LiteralPath .\Project_CE` trước khi dùng các lệnh trên.

### IntelliSense khi mở thư mục cha

Khi mở trực tiếp `Project_CE`, PlatformIO tạo cấu hình C/C++ cho Yolo UNO. Khi mở `ĐACN`, VS Code dùng cấu hình ở thư mục cha. Để IntelliSense đọc đúng `Arduino.h` của ESP32-S3 cho `main.cpp`, đặt `C_Cpp.default.compileCommands` trong `ĐACN/.vscode/settings.json` thành `${workspaceFolder}/Project_CE/compile_commands.json`.

Chạy `.\firmware\yolo.ps1 compiledb` từ `Project_CE` để tạo lại tệp này sau khi đổi vị trí dự án, board, thư viện hoặc cờ biên dịch. Tệp chứa đường dẫn cục bộ của máy. Các tệp giả lập trong `firmware/test/host` chỉ dùng cho kiểm thử trên máy tính.

## Nạp và mở Serial Monitor

Kiểm tra [cấu hình Flash 8 MB](boards/yolo_uno.json) với phiên bản board đang dùng. **Lệnh `upload` thay firmware hiện tại trên board.** Đóng cửa sổ đang giữ cổng COM trước khi nạp. Thay `COM7` trong ví dụ bằng cổng của Yolo UNO do `ports` báo. Nếu Windows đổi cổng sau khi nạp, chạy lại `ports` và dùng cổng mới cho `monitor`.

```powershell
.\firmware\yolo.ps1 upload -Port COM7
.\firmware\yolo.ps1 monitor -Port COM7
```

Chỉ dùng một cửa sổ nạp hoặc mở COM tại một thời điểm. Nếu đã nạp bản mới trong VS Code, chỉ chạy lệnh `monitor`. Trong PlatformIO, chọn **Project_CE → yolo_uno → Monitor** hoặc **Upload and Monitor** để xem log ngay sau khi nạp.

Khi mở Serial Monitor ở 115200 baud, [bộ lọc của dự án](monitor/filter_led_status.py) tự gửi `ledstatus` một lần. Nếu cả hai LED đang tắt, Monitor hiển thị `LED1=OFF, LED2=OFF`. Nếu đang chạy, Monitor hiển thị số chu kỳ hiện tại và trạng thái hai LED. Việc mở Monitor không bắt đầu hoặc khởi động lại bài thử. Nhấn Enter để gửi lệnh và Ctrl+C để đóng Monitor.

Monitor tự hiện log mỗi lần đổi kênh. Nếu cửa sổ vẫn trống, hãy kiểm tra dòng `Terminal on COM7 | 115200 8-N-1` với đúng cổng của board và gõ `ledstatus`. Nếu dùng phần mềm Serial khác, gửi `ledstatus` để xem ngay trạng thái hiện tại. Sau khi sửa `platformio.ini`, đóng và mở lại Monitor để áp dụng cấu hình.

Gõ `Start` hoặc `Stop` trực tiếp vào Monitor, không kèm dấu ngoặc kép. Nhấn Enter để gửi. Bộ lọc xử lý các lần xóa và gõ lại của bộ gõ tiếng Việt trước khi chuyển dòng lệnh sang UTF-8. Giữ nguyên thứ tự `led_status, send_on_enter` trong `platformio.ini` để bộ lọc nhận đủ dòng. Sau khi cập nhật bộ lọc, đóng và mở lại Monitor.

Nếu gặp `unknown_command`, kiểm tra chữ cuối cùng trên màn hình. Ví dụ, lệnh phải là `Start` với chữ `a` không dấu. Có thể dán nguyên lệnh hoặc chuyển bộ gõ sang tiếng Anh để kiểm tra. Khoảng trắng ở đầu và cuối lệnh được bỏ qua. Dòng quá dài hoặc chứa mã điều khiển như phím mũi tên sẽ bị từ chối.

### Đèn báo khởi động

Sau khi PlatformIO nạp xong và board khởi động, **LED D13 (GPIO48) nháy 3 lần**. Mỗi lần sáng 150 ms và tắt 150 ms. Sau 0,9 giây D13 tắt hẳn. Hai LED NIR và NeoPixel vẫn tắt khi board chờ lệnh.

Hiệu ứng cũng chạy khi nhấn Reset hoặc cấp nguồn lại. Chỉ bấm Build trên máy tính sẽ không làm LED nháy. Xem `SUCCESS` trong PlatformIO để xác nhận lần nạp. Lệnh `status` trả về `"boot_blinks":3` nếu MCU đọc lại đủ ba cặp mức HIGH/LOW trên GPIO48. Trạng thái kết nối cảm biến được báo riêng.

### Đọc OPT101 tại J4

Theo Hình 5 và Bảng 8 của báo cáo thiết kế, J4.3 và J4.4 nối chung. Tín hiệu qua R28 và C14 đến A0 tại U1.7. OPT101 xuất điện áp analog. Thiết bị cần phản hồi trên I²C là ADS1115 tại U1. Phép đọc này hoạt động độc lập với J6, J7 và J11.

| Lệnh | Kết quả |
| --- | --- |
| `scan` | Khi hai LED tắt, kiểm tra các địa chỉ `0x48`–`0x4B` và `0x29`. Với mạch trong báo cáo, cần thấy `0x49` trong `addresses`. |
| `adsregs` | Xem cấu hình và ngưỡng của U1 tại `0x49`. Chỉ đọc thanh ghi, không khởi động chuyển đổi hay điều khiển LED. |
| `opt101` | Đọc A0 một lần, giữ nguyên trạng thái LED. Sau `Stop`, đây là điện áp nền kể cả ánh sáng phòng. |
| `optwatch` | Tắt cả hai LED và đọc A0 liên tục mỗi 1 giây. Có thể che và mở đầu thu để so sánh điện áp. |
| `ads1115` | Khi đã dừng, lấy 100 mẫu A0 và một mẫu trên mỗi chân A2, A3 nối GND. Cả hai LED đều tắt. |
| `optmeasure` | Khi đã dừng, đo nền rồi bật lần lượt J8 và J9 trong thời gian ngắn để đọc A0. Trả về điện áp từng nhánh và mức chênh so với nền, sau đó hai LED ở trạng thái tắt. |
| `optavg` | Đo như `optmeasure` với 8 mẫu liên tiếp mỗi trạng thái, trả về điện áp trung bình, độ lệch chuẩn và mức chênh so với nền. |
| `Start` | Mỗi LED sáng 30 giây. Lấy mẫu đầu sau khi bật khoảng 20 ms, sau đó mỗi 1.000 ms, thông thường 30 mẫu mỗi chu kỳ. |
| `Stop` | Dừng đọc định kỳ và tắt hai LED. |

Ví dụ giả lập khi gửi `optwatch` ở mốc 1.000 ms, sau đó gửi `Start` ở mốc 3.000 ms. Các dòng giữa chu kỳ 1 được lược bớt.

```text
[1020 ms] LED1=OFF, LED2=OFF | OPT101=0.010500 V | ADC=84
[2020 ms] LED1=OFF, LED2=OFF | OPT101=0.010625 V | ADC=85
[3020 ms] CHU KỲ 1 | LED1=ON, LED2=OFF | OPT101=1.370000 V | ADC=10960
[4020 ms] CHU KỲ 1 | LED1=ON, LED2=OFF | OPT101=1.370125 V | ADC=10961
...
[32020 ms] CHU KỲ 1 | LED1=ON, LED2=OFF | OPT101=1.370000 V | ADC=10960
[33020 ms] CHU KỲ 2 | LED1=OFF, LED2=ON | OPT101=0.920000 V | ADC=7360
[34020 ms] CHU KỲ 2 | LED1=OFF, LED2=ON | OPT101=0.920125 V | ADC=7361
```

Đóng Monitor không gửi `Stop`. Khi mở lại, Monitor tiếp tục hiển thị chế độ đang chạy. Nếu một lệnh đo khác chiếm nhiều thời gian, firmware bỏ qua mốc đã lỡ và tiếp tục theo lịch mỗi giây. Gửi `Stop` trước khi thực hiện các phép đo riêng nếu muốn tách log.

Bản ghi USB `type=opt101` chứa `uptime_ms` tính từ khi khởi động, `phase` (0 khi dừng), `led1`, `led2`, `raw` và `voltage_v`. [ADS1115](https://www.ti.com/lit/ds/symlink/ads1115.pdf) đo AIN0 so với GND ở dải ±4,096 V, 128 SPS, mỗi lần lấy một mẫu. Điện áp bằng `raw × 0,000125 V`. Dấu `[> 2 V]` nhắc kiểm tra khả năng bão hòa của [OPT101](https://www.ti.com/lit/ds/symlink/opt101.pdf) khi cấp 3,3 V. Đây chỉ là ngưỡng cảnh báo thử nghiệm. Lệnh `measure` bên dưới vẫn dùng dải ±2,048 V.

Firmware kiểm tra hai chân LED trước và sau mỗi lần chuyển đổi `opt101`, kể cả mẫu tự động. Nếu mức chân khác pha dự kiến, firmware ra lệnh tắt hai LED và dừng lịch lấy mẫu. Phản hồi chứa `led_gpio_readback` và bỏ cả `raw` lẫn `voltage_v`.

Khi thử đầu thu, gửi `Stop`, che kín OPT101 và gõ `opt101`. Mở che và đọc lại dưới ánh sáng phòng. Có thể đối chiếu với điện áp giữa J4.4 và GND. Mỗi số đo là điện áp tại thời điểm lấy mẫu, chưa trừ nền. Theo mục 2.2 của báo cáo, để tính tín hiệu của một LED, lấy điện áp khi bật trừ điện áp nền khi cả hai tắt trong cùng điều kiện.

Nếu đọc lỗi, bản ghi chỉ báo lỗi và trạng thái, không gán điện áp bằng 0. Khi thấy `i2c_scl_low`, `i2c_sda_low` hoặc `i2c_timeout`, kiểm tra cáp J1 và các mô-đun trên bus. Khi thấy `ads1115_missing`, kiểm tra nguồn 3,3 V giữa U1.1 và U1.2, ADDR tại U1.5 và kết quả `scan`. Ngắt nguồn trước khi tháo lắp hoặc đo thông mạch. Chỉ thấy `0x48` chưa đủ để kết luận đó là ADC vì J6 cũng dùng địa chỉ này. Không có phản hồi I²C chưa cho biết tình trạng OPT101.

### Kiểm tra ADS1115 với hai LED tắt

Gửi `Stop`, che kín J4 rồi gửi `ads1115`. Giữ nguyên điều kiện chiếu sáng cho đến khi nhận đủ kết quả, thường khoảng một giây. Ví dụ giả lập trên Monitor

```text
[123 ms] ADS1115 | Trung bình 100 mẫu | A0 (OPT101)=0.008063 V | SD=0.50 mã ADC
Chẩn đoán (mã ADC) | A0=64…65 | A2=-1 | A3=2
```

- **A0** đo điện áp OPT101. Dòng thứ hai cho biết mã nhỏ nhất và lớn nhất trong 100 lần đọc. Mở che và lặp lại để kiểm tra đáp ứng của đầu thu. ACK ở `0x49` chỉ xác nhận có thiết bị I²C trả lời.
- **A2, A3** là hai đầu vào nối GND ở U1.9 và U1.10 theo KiCad. Giá trị dự kiến gần 0, có thể âm vài mã. Nếu chênh nhiều, kiểm tra chân U1 và GND. Firmware giữ nguyên các giá trị này, không dùng chúng để tự bù A0.
- **SD** là độ lệch chuẩn mẫu (chia cho `N − 1`) của các mã A0. Nhân với 125 µV để đổi sang điện áp. Nguồn sáng thay đổi trong lúc đo cũng làm SD tăng.

Các lệnh đọc J4 kiểm tra trạng thái ADC trước khi yêu cầu chuyển đổi mới. Khi gặp `ads1115_busy`, chờ rồi gửi lại lệnh. Với `ads1115_config`, gõ `Stop` rồi `adsregs`. Bản ghi `ads_regs` gồm `config` và `config_repeat` đọc bằng repeated START, `config_stop` đọc với STOP sau khi chọn thanh ghi, cùng `lo_thresh` và `hi_thresh`. Khi `opt101` gặp lỗi cấu hình hoặc ADC bận, trường `ads_config` chứa giá trị tại thời điểm lỗi.

Sau khi ADS1115 vừa được cấp nguồn, CONFIG mặc định là `0x8583`. Nếu chỉ reset Yolo UNO, U1 có thể giữ cấu hình cũ. Cụ thể, `0xC380` kèm hai ngưỡng `0x0000` và `0x8000` là cấu hình A0 dùng chân ALERT/RDY báo chuyển đổi xong. Firmware chấp nhận tổ hợp này, khởi động một phép đo mới và kiểm tra CONFIG trở thành `0xC383` sau khi đọc A0. Chân ALERT/RDY trên mạch để hở. Các ngưỡng vẫn được giữ nguyên. Với cấu hình lạ, kiểm tra U1 và địa chỉ trước khi đo tiếp. Xem mục 7.4.2.1, 8.1.3 và 8.1.4 trong [datasheet ADS1115](https://www.ti.com/lit/ds/symlink/ads1115.pdf).

### Đo hai nhánh với OPT101 và ADS1115

Chỉ cần J1, J2, J5, hai LED ở J8 và J9, OPT101 ở J4 và ADS1115 tại U1. Sau khi mở Monitor ở 115200 baud, gửi từng lệnh sau và nhấn Enter.

1. Gửi `Stop` để dừng chu kỳ 30 giây.
2. Gửi `scan` và kiểm tra `addresses` có `0x49`. Gửi `opt101` để kiểm tra điện áp nền với cả hai LED tắt.
3. Gửi `optmeasure` để lấy một mẫu A0 mỗi trạng thái hoặc `optavg` để lấy trung bình 8 mẫu mỗi trạng thái. Firmware chờ 20 ms cho tín hiệu ổn định trước khi lấy mẫu đầu tiên của mỗi nhóm. Mỗi LED chỉ sáng trong thời gian chờ và chuyển đổi ADC của nhánh tương ứng. Bài thử chỉ chạy một lần. Các lệnh đo chạy tuần tự, lệnh tiếp theo được xử lý khi phép đo kết thúc.

Ví dụ với dữ liệu giả lập

```text
[123 ms] OPT101 | Nền=0.008000 V | ADC=64
LED1 (J8)=1.370000 V | Trừ nền=+1.362000 V | ADC=10960
LED2 (J9)=0.331250 V | Trừ nền=+0.323250 V | ADC=2650
```

Trong JSON `opt_measure`, `dark`, `led1` và `led2` đều có `raw` và `voltage_v` cùng dải ±4,096 V. Mỗi nhánh có thêm `delta_v` bằng điện áp khi bật trừ điện áp nền chung, giữ cả dấu âm. Giữ ánh sáng phòng và vị trí đầu thu ổn định trong suốt phép đo. `all_off` phản ánh mức GPIO sau khi đo.

Với `optavg`, JSON `opt_avg` có cùng ba trạng thái. Mỗi `delta_v` lấy trung bình khi bật trừ trung bình nền. Cả `opt_avg` và `ads1115` ghi số mẫu A0 mỗi nhóm trong `samples`, điện áp trung bình trong `voltage_v` và thống kê mã ADC trong `mean_raw`, `min_raw`, `max_raw`, `stddev_raw`. Nếu **bất kỳ mẫu nào** trong nhóm vượt 2 V, `over_2v` là `true` và Monitor hiện `[> 2 V]` kể cả khi trung bình thấp hơn. Nếu đọc lỗi, firmware bỏ cả bộ kết quả.

Nếu đang chạy `Start`, lệnh trả `led_test_busy` và giữ nguyên chu kỳ. Nếu không đọc được nền, firmware không bật LED. Nếu lỗi trong pha sáng, firmware đưa chân điều khiển về HIGH và bỏ bộ số đo. Khi thấy `led_gpio_readback`, kiểm tra J2. Lệnh `measure` vẫn dành cho cấu hình có thêm J6, J7 và đường tham chiếu A1.

### Thử hai LED xen kẽ trước khi đo

**Mỗi LED bật 30 giây. Một vòng dài 60 giây.** Gõ `Start` để chạy liên tục đến khi gõ `Stop`. Nhấn Enter sau mỗi lệnh. Cả hai lệnh đều hoạt động khi thiếu cảm biến I²C và chấp nhận chữ hoa hoặc chữ thường. Mỗi lần đổi kênh, firmware đưa kênh đang bật về HIGH, kiểm tra cả hai chân đã HIGH rồi mới kéo kênh tiếp theo xuống LOW.

Trên PlatformIO Serial Monitor, mỗi **CHU KỲ** là một lượt 30 giây. Số thứ tự bắt đầu lại từ 1 khi chạy bài thử mới. Log phản ánh mức GPIO đọc lại trên ESP32. Để kiểm tra dòng qua LED, đo điện áp hai đầu R1 và R2 theo bảng sau.

| Trạng thái | GPIO18 (LED1, J8) | GPIO21 (LED2, J9) | R1 | R2 |
| --- | --- | --- | --- | --- |
| Chu kỳ lẻ | LOW | HIGH | Có sụt áp | ≈ 0 V |
| Chu kỳ chẵn | HIGH | LOW | ≈ 0 V | Có sụt áp |
| Sau `Stop` | HIGH | HIGH | ≈ 0 V | ≈ 0 V |

Ví dụ dưới đây chỉ giữ các dòng chuyển trạng thái LED và lược các dòng OPT101 trong mỗi chu kỳ.

```text
LED1=OFF, LED2=OFF
Start
CHU KỲ 1:
LED1=ON, LED2=OFF
CHU KỲ 2:
LED1=OFF, LED2=ON
CHU KỲ 3:
LED1=ON, LED2=OFF
CHU KỲ 4:
LED1=OFF, LED2=ON
CHU KỲ 5:
LED1=ON, LED2=OFF
Stop
ĐÃ DỪNG
LED1=OFF, LED2=OFF
```

- Gõ `ledstatus` để xem lại trạng thái hiện tại mà không tăng số chu kỳ. Lệnh `status` báo trạng thái hai LED và truy vấn thêm cảm biến I²C.
- Gõ `Stop` để tắt cả hai ngay giữa chu kỳ. Ctrl+C chỉ đóng Monitor, board vẫn chạy nếu chưa nhận `Stop`.
- Gõ `Start` sau khi dừng để chạy lại từ LED1, chu kỳ 1. Gửi lại lệnh trong lúc chạy không đặt lại đồng hồ. Lệnh cũ `ledtest` vẫn có tác dụng như `Start`.
- Trước khi đo, gửi `Stop`, chờ `LED1=OFF, LED2=OFF` rồi gửi `measure`. Nếu đang chạy, `measure` trả về `led_test_busy`. Sau khi đo xong, dùng `Start` để tiếp tục chạy xen kẽ.

Bộ lọc PlatformIO định dạng log thử LED, `opt101`, `ads1115`, `optmeasure` và `optavg`. Lệnh `status`, `scan` và `measure` vẫn hiển thị dạng JSON. Qua USB, bản ghi `led_test` vẫn chứa `led1`, `led2`, `uptime_ms` và `active_gpio`. Trường `phase` là số hiển thị sau chữ **CHU KỲ** hoặc 0 khi không chạy. Giá trị `"cycles":0` nghĩa là không giới hạn số vòng. Nếu trạng thái hai LED mâu thuẫn với `phase` hoặc `gpio_ok` là `false`, Monitor giữ nguyên JSON để chẩn đoán.

Nếu đọc lại GPIO sai, firmware dừng chuỗi, đặt cả hai chân về HIGH và báo `led_gpio_readback`. Kiểm tra mạch trước khi chạy lại. Sau lệnh `Stop`, `"state":"stopped"`, `"gpio_ok":true` và `"all_off":true` xác nhận mức logic tại MCU. Thứ tự J8/J9 phụ thuộc hai dây tín hiệu J2. Để xác nhận ánh sáng phát ra, kiểm tra từng kênh với đầu thu hồng ngoại.

### Kiểm tra cảm biến và thu một khung

1. `status` phải báo `"led_count":2`, mặc định `"led_gpio":[18,21]`, `"sda_gpio":11` và `"scl_gpio":12`. Nếu thấy ba GPIO, board vẫn chạy bản ba kênh. Kiểm tra `ads1115_ack`, `tmp117` và `tsl2591` đều là `true`. Hai cảm biến phụ có thanh ghi ID. ACK tại `0x49` chỉ cho biết có thiết bị trả lời.
2. `measure` yêu cầu đủ ba thiết bị I²C. Khi nguồn J5 đã nối, firmware tích phân ánh sáng nền với hai LED tắt, đọc nhiệt độ gần nhất, đo cặp ADC tối rồi bật riêng từng LED theo thứ tự J8 → J9. Mỗi LED tắt ngay sau khi đọc cặp ADC, kể cả khi đọc lỗi. Firmware không tự kiểm tra được nguồn J5.
3. Một phản hồi có trường `error` không chứa mẫu đo. Kiểm tra dây và địa chỉ nếu gặp `ads1115_missing`, `tmp117_id` hoặc `tsl2591_id`. Với `tmp117_read` ngay sau khi cấp nguồn, chờ mẫu nhiệt đầu tiên rồi thử lại. Với `ads1115_dark` hoặc `ads1115_lit`, kiểm tra bus và cấu hình ADC bằng `adsregs`. Firmware từ chối bắt đầu đo nền khi ADC bận hoặc cấu hình ban đầu không hợp lệ.
4. Nếu mức GPIO trước, giữa hoặc sau khi đọc cặp A0/A1 sai với trạng thái dự kiến, firmware đặt cả hai chân về HIGH, hủy khung và báo `led_gpio_readback`.

## Đọc dữ liệu

| Trường trong khung `nir_raw` | Ý nghĩa |
| --- | --- |
| `uptime_ms` | Thời gian từ lúc khởi động tới khi nhận lệnh, đơn vị ms |
| `led_count`, `led_gpio` | Số kênh và GPIO theo thứ tự J8, J9 |
| `temperature_c` | Nhiệt độ chip TMP117, °C |
| `ambient_ch0`, `ambient_ch1` | Số đếm toàn phổ và hồng ngoại của TSL2591, gain thấp, tích phân 100 ms |
| `dark`, `led1_940`, `led2_850` | Mỗi trạng thái chứa `opt101` và `reference` là mã ADC có dấu của AIN0 và AIN1, đọc lần lượt |

ADS1115 dùng single-shot, 128 SPS, PGA ±2,048 V, 62,5 µV/mã. Tốc độ trên là tốc độ chuyển đổi của ADC. Một khung cần sáu chuyển đổi (ba trạng thái × hai đầu vào) cùng thời gian đo nền. Độ trễ ổn định 5 ms trong [acquisition.cpp](src/app/acquisition.cpp) là giá trị khởi đầu cần kiểm tra trên mạch. Đối chiếu thanh ghi với datasheet [ADS1115](https://www.ti.com/lit/ds/symlink/ads1115.pdf), [TMP117](https://www.ti.com/lit/ds/symlink/tmp117.pdf) và [TSL2591](https://look.ams-osram.com/m/c901de8e97608f8/original/TSL2591-DS000338.pdf).

Giữ dữ liệu đo riêng với `ml/data/reference/` và `ml/results/run/`. Mô hình Python nhận độ hấp thụ theo thứ tự 850/940/1050 nm. Khung hai kênh không xuất `led3_nir` và chưa đủ đầu vào cho mô hình này. Không điền số 0 hay dùng AIN1 thay cho bước sóng thiếu. Cần hiệu chuẩn riêng trên thiết bị. Xem [kế hoạch kiểm chứng](../docs/hardware/HARDWARE_READINESS.md).

## Cấu trúc và thư viện

| Mô-đun | Vai trò |
| --- | --- |
| [main.cpp](src/main.cpp) | Điều phối USB, LED và lịch lấy mẫu. |
| [Cấu hình bo](include/board/yolo_uno.h) và [khởi động](src/board/startup.cpp) | Chân J1, J2, địa chỉ cảm biến, tốc độ bus, D13 và NeoPixel. |
| [Ứng dụng](src/app/) | Thực thi lệnh, kiểm tra trạng thái LED và điều phối đo. |
| [Driver cảm biến](src/drivers/) | Thanh ghi, kiểm tra ID, chuyển đổi ADC và đọc cảm biến phụ. |
| [HAL](src/hal/) | Giao dịch Wire, mức chân active-low và bộ đếm thời gian. |
| [Bộ đệm Serial](include/protocol/serial_command_buffer.h) và [giao thức](src/protocol/serial_protocol.cpp) | Nhận lệnh, loại dòng không hợp lệ và xuất JSON qua USB. |

Xem [kiến trúc firmware](../docs/ARCHITECTURE.md) để tra cứu các trạng thái và luồng đo.

`Project_CE` biên dịch độc lập. Từ `IoT-Env-Monitor` bản `8a9c553` ([MIT](LICENSE.IoT-Env-Monitor)), dự án giữ [cấu hình Yolo UNO](boards/yolo_uno.json), Arduino ESP32-S3, USB CDC và hai [thư viện PlatformIO](../platformio.ini) mà [firmware](src/main.cpp) trực tiếp sử dụng.

| Thư viện | Công dụng trong phép đo |
| --- | --- |
| ArduinoJson 7.4.3 | Đóng gói số đo, thời điểm, trạng thái LED và lỗi để gửi qua Serial USB. |
| Adafruit NeoPixel 1.15.5 | Tắt đèn RGB tích hợp trên GPIO45 khi khởi động để hạn chế ánh sáng lọt. |

[Lớp I²C](src/hal/i2c.cpp) dùng `Wire` có sẵn trong Arduino để hỗ trợ các driver ADS1115, TMP117 và TSL2591. Địa chỉ I²C theo Bảng 10 của [báo cáo mạch](../docs/hardware/Report.pdf#page=17), thống nhất với mục 2.1 của `hk261-đagđ1-135-update.pdf`. Các chân LED và địa chỉ trong đề xuất ban đầu không thay thế cấu hình này.

Hình 3 của `hk261-đagđ1-135.pdf` mô tả quy trình bật lần lượt từng nguồn, đọc ADC và xuất khung có thời điểm đo. Firmware hiện điều khiển hai nhánh J8 và J9. Mục 6 của bản cập nhật chọn OLS ba kênh để nghiên cứu tiếp. Chưa dùng mô hình đó cho dữ liệu hai kênh hoặc gán bước sóng cho J10 khi chưa chốt linh kiện (mục 8.2 của [báo cáo mạch](../docs/hardware/Report.pdf#page=25)).

## Kiểm thử trên máy tính

Tại thư mục `Project_CE`, cài g++ và PlatformIO. Trên Windows, chạy lệnh sau bằng PowerShell.

```powershell
.\firmware\yolo.ps1 check
```

Trên Linux, chạy `python tools/firmware/check.py` bằng Python có cài PlatformIO. Cả hai lệnh đều kiểm tra mã C++, bộ lọc Monitor, biên dịch firmware và kiểm tra giao thức USB bằng phần cứng giả lập. Xem [quy trình kiểm thử](../docs/TESTING.md) để chạy riêng từng bước.
