# Phần cứng, datasheet và giới hạn chuyển giao

Ngày kiểm tra nguồn: **30/10/2026**. Các URL, thông số và caveat dùng bởi chương trình nằm tại `ml/config/study.json` (mục `hardware`); tài liệu dưới đây bổ sung giải thích và vị trí nguồn. Đây là nghiên cứu tính khả thi trên cấu hình trong Proposal, chưa phải kết quả thử nghiệm thiết bị. Các công thức phân tích bên dưới không tạo tín hiệu thu nhận, bộ lọc hoặc quy tắc loại mẫu.

## Tài liệu và mã của mạch NIR

| Cần kiểm tra | Tài liệu hoặc mã nguồn |
| --- | --- |
| Thiết kế mạch và đầu nối | [Báo cáo mạch](Report.pdf) và [sơ đồ kết nối Yolo UNO – NIR](So-do-ket-noi-Yolo-UNO-NIR.pdf) |
| Khởi động, GPIO và địa chỉ I²C | [Khởi động bo](../../firmware/src/board/startup.cpp), [cấu hình Yolo UNO](../../firmware/include/board/yolo_uno.h) và [bus I²C](../../firmware/src/hal/i2c.cpp) |
| Giao tiếp từng cảm biến | [ADS1115](../../firmware/src/drivers/ads1115.cpp), [TMP117](../../firmware/src/drivers/tmp117.cpp), [TSL2591](../../firmware/src/drivers/tsl2591.cpp) |
| Trình tự đo và trạng thái LED | [Thu mẫu](../../firmware/src/app/acquisition.cpp), [điều khiển LED](../../firmware/src/app/led_controller.cpp) và [giao thức Serial](../../firmware/src/protocol/serial_protocol.cpp) |
| Điện áp nền ở A0 | [Đồ thị 681 mẫu OPT101](opt101-drift-681.html). Tệp HTML cần tải thư viện vẽ đồ thị qua mạng. |

Các tệp phần cứng được lưu riêng với [dữ liệu tham chiếu dùng cho hiệu chuẩn](../study/DATASET.md).

## Cấu hình nền tảng

**Khi đấu mạch NIR_Glucose_System, dùng [bảng chân và địa chỉ của firmware](../../firmware/README.md#đấu-dây-trước-khi-đo).** J5 lấy 5 V và GND từ Yolo UNO, J1 nối I2C4 và J2 nối D10–D9. Firmware thu hai kênh 940 và 850 nm vì J3 chưa nối. PCB dùng ADS1115 ở `0x49` với hai đầu vào AIN0 và AIN1, TMP117 ở `0x48`, TSL2591 ở `0x29` và các MOSFET AO3400A. Các thông số dưới đây mô tả cấu hình nghiên cứu theo Proposal.

[Proposal gốc](../Proposal.md) đặt mục tiêu đo **truyền qua dung dịch trong cuvette** với ba LED 850/940/≈1050 nm → OPT101 → ADS1115 → Yolo UNO/ESP32-S3. TMP117 và TSL2591 cung cấp thông tin về điều kiện đo. Xem [phạm vi hiện hành](../SCOPE.md) để phân biệt các kênh nghiên cứu và cấu hình đang triển khai.

## Những thông số đã xác minh

| Mã và nguồn | Thông số dùng để đối chiếu | Giới hạn diễn giải |
| --- | --- | --- |
| H01 · [TSAL6200, Vishay 81010, rev. 2.4, tr. 1–2](https://www.vishay.com/docs/81010/tsal6200.pdf) | Đỉnh 940 nm, bề rộng phổ 30 nm, góc nửa cường độ ±17°. Dòng thuận tối đa 100 mA. | Công suất quang 40 mW và điện áp thuận 1,35 V là giá trị điển hình ở 100 mA với điều kiện xung trong tài liệu. Cần đo lại tại dòng làm việc. |
| H02 · [VSLY5850, Vishay 83160, rev. 1.2, tr. 1–2](https://www.vishay.com/docs/83160/vsly5850.pdf) | Đỉnh điển hình 850 nm trong khoảng 840–870 nm, bề rộng phổ 30 nm, góc nửa cường độ **±3°**. Dòng tối đa 100 mA. | Proposal ghi khoảng ±18°. Kiểm tra lại hình học đường quang. Điện áp 1,65 V và công suất 55 mW điển hình được công bố ở 100 mA. |
| H03 · [OPT101, TI SBBS002B, mục 6.3–6.8](https://www.ti.com/lit/ds/symlink/opt101.pdf) | Nguồn 2,7–36 V, hồi tiếp 1 MΩ. Offset 5–10 mV, điển hình 7,5 mV. Bảng 6.5 ghi mức ra cao tối thiểu VS−1,3 V và điển hình VS−1,15 V. | Đáp ứng 0,45 A/W chỉ ở 650 nm. Hình 1 chưa bảo đảm độ nhạy ở 1050 nm. Với nguồn 3,3 V, mức 2 V là mốc cảnh báo trong firmware. Ngưỡng bão hòa và băng thông thực cần đo lại theo tải và điều kiện nguồn, kể cả khi tài liệu nêu 14 kHz. |
| H04 · [ADS1115, TI SBAS444E, mục 5.3, 6.1 và 7.3.3](https://www.ti.com/lit/ds/symlink/ads1115.pdf) | ADC 16 bit có dấu, 8–860 SPS, nguồn 2,0–5,5 V. Dòng điển hình 150 µA khi chuyển đổi liên tục. | Thang PGA xác định bước mã. Điện áp vận hành ở chân vào nằm trong GND…VDD, khác giới hạn tuyệt đối GND−0,3…VDD+0,3 V. Đo đơn cực dương dùng nửa dương của dải mã. |
| H05 · [TMP117, TI SNOSD82D, tr. 1 và mục 7.4](https://www.ti.com/lit/ds/symlink/tmp117.pdf) | Sai số tối đa ±0,1 °C trong −20…50 °C, bước mã 0,0078125 °C. Nguồn tối thiểu 1,7 V trong −55…70 °C và 1,8 V cho toàn dải nhiệt. | Dòng điển hình 3,5 µA ứng với chu kỳ 1 Hz. Để suy nhiệt độ dung dịch từ nhiệt độ chip cần kiểm tra tiếp xúc nhiệt và độ trễ. |
| H06 · [TSL2591, ams OSRAM DS000338 v3-00, tr. 1, 6–7, 11 và 16](https://look.ams-osram.com/m/c901de8e97608f8/original/TSL2591-DS000338.pdf) | CH0 toàn phổ, CH1 hồng ngoại. Nguồn 2,7–3,6 V, dòng điển hình 275 µA ở 3 V, thời gian tích phân 100–600 ms. | Tốc độ tích phân không cho phép đo ánh sáng nền độc lập ở mỗi chuyển đổi ADC 860 SPS. Lux xấp xỉ đáp ứng mắt người. Vẫn cần xác nhận đáp ứng 850–1050 nm và vị trí cơ khí. |
| H07–H08 · [ESP32-S3 v2.2, CPU/Memory](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf) và [Yolo UNO](https://ohstem.vn/san-pham/yolo-uno/) | Hai lõi LX7, tối đa 240 MHz, 512 KB SRAM nội và FPU đơn chính xác. [Cấu hình PlatformIO](../../firmware/boards/yolo_uno.json) chọn Flash 8 MB. | Trang OhStem từng ghi 16 MB trong mô tả và 4 MB ở danh sách kỹ thuật. Cần xác nhận Flash, chân GPIO và RAM còn khả dụng trên đúng phiên bản board. |

**Thang đo ADS1115.** Lệnh `measure` dùng ±2,048 V, tương ứng 62,5 µV/mã. Các lệnh kiểm tra OPT101 như `opt101` và `optavg` dùng ±4,096 V, tương ứng 125 µV/mã. Xem [hướng dẫn đọc dữ liệu](../../firmware/README.md#đọc-dữ-liệu) để chọn đúng thang theo từng lệnh.

**H09–H10.** [Proposal](../Proposal.md) còn để ngỏ mã LED gần 1050 nm và mã ba N-MOSFET. Thiết kế KiCad ghi sáu AO3400A. Cần kiểm tra phổ phát, điện áp và công suất LED3, cùng `RDS(on)`, tổn hao và nhiệt của MOSFET tại điện áp gate thực tế. Chỉ biết `VGS(th)` chưa đủ để đánh giá khả năng dẫn ở 3,3 V. Phép tính `I²R = 0,1875 W` với 50 mA qua 75 Ω chỉ áp dụng cho giả thiết trong Proposal. Trên mạch hiện tại, R1–R3 là điện trở cảm biến dòng 100 Ω. Xem [kế hoạch đo trên mạch](HARDWARE_READINESS.md).

## Từ phổ tham chiếu đến ba kênh LED

Giá trị phổ tại 850/940/1050 nm chỉ là **đặc trưng tham chiếu gần bước sóng**, không phải mẫu của ba LED thật. Tín hiệu kênh i về nguyên lý phụ thuộc tích phân:

\[
V_i-V_{\mathrm{offset}}\propto R_f\int E_i(\lambda)\, T(\lambda, c, T_s, l)\, R_{\mathrm{OPT}}(\lambda)\, d\lambda.
\]

E là phổ phát và ghép quang, T là truyền qua theo nồng độ c, nhiệt độ mẫu Ts và chiều dài l; ROPT là đáp ứng detector. Đây là biểu thức kỹ thuật cho phép ghép quang–điện tuyến tính, không phải quan hệ hiệu chuẩn glucose đã biết. Thiếu E thực đo, đường quang và đáp ứng hệ thống thì không được tích phân bằng hệ số bịa đặt. Chọn ba giá trị phổ hữu ích để kiểm tra thuật toán với cùng số đầu vào dự kiến; không xác nhận khả năng phân biệt glucose bằng phần cứng.

Hiệu chuẩn hấp thụ quang thường dùng A10=log10(Iblank/Isample), nhưng phải biết quy ước log, mẫu blank, chiều dài cuvette và điều kiện của nguồn dữ liệu. Không chuyển số hấp thụ từ phổ kế thành điện áp ADC khi thiếu ánh xạ vật lý. Mô hình hồi quy chỉ có ý nghĩa trong miền đặc trưng và thang đơn vị đã được hiệu chuẩn.

## Phân tích lượng tử hóa có điều kiện

Để đánh giá mức khuếch đại sai số của mô hình đã chọn, có thể xét riêng một kịch bản toán học: net blank Vb>0 và net sample Vs>0 đã được xác định; A10=log10(Vb/Vs); mỗi điện áp có sai số lượng tử độc lập đều ±q/2. Khi đó:

\[
\sigma_A=\frac{q}{\sqrt{12}\ln10}\sqrt{V_b^{-2}+V_s^{-2}},\quad q=62.5\,\mu V.
\]

Khi Vb = Vs = 1 V, σA ≈ 1,108×10⁻⁵ AU. Nếu cả hai bằng 0,1 V thì σA ≈ 1,108×10⁻⁴ AU. Đây là điện áp giả định để tính độ nhạy, **không phải dữ liệu đo**. Với mô hình đóng băng f và gradient J=∂f/∂A, phương sai glucose bậc nhất là JΣAJᵀ; nếu các kênh độc lập và cùng sigmaA thì sigmaGlucose=sigmaA||J||₂. Đối với mô hình tuyến tính, J chính là vector hệ số đã quy về đầu vào ban đầu.

Kết quả này chỉ là đóng góp lượng tử hóa theo giả định. Nó không bao gồm nhiễu analog, trừ tối, tương quan kênh, gain/offset/INL, sai số pha dung dịch, sai số nhiệt hoặc chuyển giao phổ kế→LED. Nếu đầu vào của dataset dùng log tự nhiên hoặc quy ước chưa rõ, phải đổi thang gradient tương ứng trước khi gắn kết quả với phần cứng. Không gọi con số này là độ bất định toàn phần hay giới hạn phát hiện glucose.

## Tính toán, bộ nhớ và năng lượng

Hồi quy tuyến tính nhiều biến, Ridge và PLS sau khi gộp hệ số đều có thể suy luận y=b+βᵀx với ba đầu vào: 3 phép nhân, 3 phép cộng; bốn hệ số float32 chiếm 16 byte, chưa tính mã chương trình, runtime, đầu vào và metadata. Có thể giữ thêm tham số chuẩn hóa nếu không gộp chúng; phải thống nhất export với thực thi. Huấn luyện thực hiện trên máy tính; không cần nhúng thư viện Python vào MCU.

SVR RBF cần tính khoảng cách và hàm mũ cho từng support vector; với m vector và p=3, payload số thực đầy đủ của support vectors, dual coefficients, scaler mean/scale, gamma và intercept là `4[m(p+1)+2p+2] byte`, chưa tính cấu trúc/allocator. Với p=3 và m=193 hiện tại, tổng là 3120 byte, gấp 195 lần 16 byte của affine ba kênh. Khả năng nằm trong SRAM phải đo trên runtime thực; lượng phép tính lớn hơn một tích vô hướng và chưa phải bằng chứng năng lượng. Độ chính xác trên dữ liệu tham chiếu vẫn là điều kiện phải xét trước khi chọn thuật toán.

Không có phép đo thời gian suy luận hoặc năng lượng trên ESP32-S3 trong dự án này. Timing Python trên máy chủ không thay thế benchmark MCU. Năng lượng phải tính từ E=∫V(t)I(t)dt trong cùng điều kiện đo; chưa biết duty cycle, dòng board và thời gian thực thi thì không công bố µJ/mẫu. Mô hình ít phép tính tạo cơ hội ngủ giữa các lần suy luận; nguồn sáng, cảm biến và kết nối vô tuyến cũng phải được đo khi đánh giá tổng năng lượng.

## Những việc cần xác minh khi có phần cứng

1. Chốt mã LED3, đối chiếu MOSFET và phiên bản Yolo UNO, xác nhận GPIO, nguồn và bus I²C.
2. Đo phổ phát ở dòng làm việc, đáp ứng detector tại từng kênh và ghép quang qua cuvette.
3. Xác định chiều dài quang, blank, thang log và hệ số hiệu chuẩn trên chính thiết bị.
4. Đánh giá điện áp, headroom, nhiễu và sai số tổng; LSB ADC không cung cấp độ nhạy glucose.
5. Đo nhiệt độ dung dịch, độ trễ TMP117 và ảnh hưởng nhiệt trên nồng độ ước lượng; không áp hệ số của bước sóng khác.
6. Thu các lần pha độc lập trên nhiều ngày, nồng độ tham chiếu và độ bất định; chia theo lô/ngày trước khi hiệu chuẩn.
7. Kiểm chứng chuyển giao mô hình bằng tập đo độc lập của thiết bị, bao gồm nhiễu do chất khác và thay đổi điều kiện quang.
8. Kiểm tra phép tính float32, đo RAM, Flash, thời gian và năng lượng trên MCU. Chỉ kết luận sẵn sàng phần cứng sau các kiểm chứng này.

Các mục trên vẫn cần kiểm chứng thực nghiệm. Firmware hiện hỗ trợ thu dữ liệu thô để kiểm tra mạch. Chưa có lọc nhiễu, hệ thống ngưỡng loại mẫu hay mô hình suy luận trên MCU.

## Ứng viên nhiệt độ và đầu ra đang dùng

Cấu hình hiện hành chọn OLS làm đại diện affine với dung sai hòa; PLS3 gần tương đương. Bốn họ đều có kết quả test riêng trong [báo cáo cùng lần chạy](../../ml/results/run/REPORT.vi.md). Ứng viên OLS có nhiệt độ nguồn thêm một hệ số và median fit: payload float32 24 byte. Đây là hiệu chuẩn thống kê với metadata nhiệt của nguồn, chưa phải bù nhiệt đã xác nhận bằng TMP117. Không có TSL2591 hoặc LED-off trong dataset để tự tạo phép đo thêm.
