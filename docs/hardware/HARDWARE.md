# Đối chiếu firmware với thiết kế NIR

Bảng dưới ghi các kết nối trên bản vẽ và chân mà phần mềm sử dụng. Tên mạng trong KiCad xác định đường nối bên trong PCB. Để xác nhận dây từ Yolo UNO tới từng chân cần đo thông mạch trên bộ cáp thực tế.

## Giao diện đang triển khai

Đối chiếu [cấu hình bo](../../firmware/include/config/yolo_uno.h), [điều khiển GPIO](../../firmware/src/hal/leds.cpp) và [trình điều khiển ADS1115](../../firmware/src/drivers/ads1115.cpp) với `03_Linh_kien/Netlist.xml` và bảng chân ở Chương 6 của CO4041. Số sau dấu chấm là chân **đầu nối hoặc đế mô-đun**. [Sơ đồ đấu nối](So-do-ket-noi-Yolo-UNO-NIR.pdf) minh họa thứ tự dây dự kiến. Tên tệp cấu hình cũ ở chân trang PDF đã được thay bằng `yolo_uno.h` trong mã nguồn.

Để thử riêng đường thu trên sơ đồ PDF, gửi `Stop`, sau đó `Start OPT` cho J4/U1 và `Start TSL` cho J7. Gửi `Stop` khi kết thúc.

| Giao diện | Kết nối theo hồ sơ | Ý nghĩa đối với firmware |
| --- | --- | --- |
| J1, I²C | J1.1 SCL tới U1.3, J1.2 SDA tới U1.4, J1.3 +3V3, J1.4 GND | SCL GPIO12, SDA GPIO11. R10 và R11 là hai vị trí kéo lên 4,7 kΩ, mặc định để trống (DNP). |
| J2.1 | `LED1_EN` tới Q4, nhánh J8 có nhãn 940 nm | Kênh thứ nhất dùng GPIO18. |
| J2.2 | `LED2_EN` tới Q5, nhánh J9 có nhãn 850 nm | Kênh thứ hai dùng GPIO21. |
| J2.3, J2.4 và J5 | J2.3 để hở, J2.4 GND. J5.1 +5V cấp cho nhánh phát và qua R27 tới +5VA, J5.2 GND | Hai nguồn dùng chung GND. Mức GPIO chỉ cho biết trạng thái điều khiển. |
| J4, OPT101 | J4.1 +3V3, J4.2/5/6 GND. J4.3 và J4.4 nối chung tại `OPT_OUT`, qua R28 (470 Ω) tới U1.7. C14 (100 nF) nối U1.7 xuống GND | `Start OPT` đọc AIN0 cả khi bật và tắt LED. Để kiểm tra đường thu cần đối chiếu điện áp ở hai phía R28. |
| U1, ADS1115 | U1.1 và U1.5 (ADDR) nối +3V3, U1.2 GND, U1.6 (ALERT/RDY) để hở, U1.9 và U1.10 nối GND | Địa chỉ 7 bit `0x49`. Phần mềm đọc trạng thái chuyển đổi qua I²C. AIN2 và AIN3 là hai điểm kiểm tra gần 0 V theo thiết kế. |
| J6, TMP117 (tùy chọn) | J6.1 +3V3, J6.2 GND, J6.3 SCL, J6.4 SDA | `Start` đọc một lần tại `0x48` khi ADD0 trên mô-đun nối GND. |
| J7, TSL2591 (tùy chọn) | J7.1 +3V3, J7.2 GND, J7.3 SCL (GPIO12), J7.4 SDA (GPIO11). Để hở INT. | [Đọc tại `0x29`](../../firmware/README.md) bằng `Start TSL` mỗi giây. Gửi `Stop TSL` để dừng riêng J7. |

**Thứ tự chân J6 và J7 khác J1.** Cả ba đầu nối dùng chung bus I²C. Trước khi cấp nguồn, kiểm tra điện trở kéo lên và chân ADD0 của TMP117. Nối ADD0 lên +3V3 sẽ làm TMP117 trùng địa chỉ `0x49` với ADS1115. Một địa chỉ có phản hồi vẫn có thể do hai thiết bị dùng chung địa chỉ.

Hai đường LED tác động mức thấp. R21 và R22 kéo lên +3V3. Nhãn cổng `D10-D9` trên J2 chưa đủ để suy ra thứ tự dây. Chỉ gán tên nhánh trên một bản ghi sau khi đối chiếu cáp và dòng qua R1, R2. Các bước sóng trong bảng là nhãn thiết kế. Hồ sơ chưa xác nhận mã LED được lắp hoặc phổ phát.

## Những kết nối còn để ngỏ

- J3.1 điều khiển `LED3_EN` cho J10. Sơ đồ ghi `LED3_NIR` và chưa chỉ định bước sóng. Firmware hai kênh không điều khiển chân này.
- J11.2 đi qua R29 tới U1.8 (AIN1), với C13 xuống GND. Hồ sơ quy định lắp R26 khi dùng photodiode và bỏ R26 khi dùng OPT101 thứ hai. Chưa xác nhận cấu hình đầu thu tham chiếu.

## Kiểm tra trên tệp

Thư mục hồ sơ là `../CO4041_Report/Minh_chung_phan_cung`, tính từ gốc `Project_CE`. Chạy [công cụ đối chiếu](../../tools/hardware/check_design.py) bằng Python 3.9 trở lên. Lệnh thứ hai so sánh thêm với bộ tệp KiCad gốc nếu có.

```sh
python tools/hardware/check_design.py
python tools/hardware/check_design.py --evidence ../CO4041_Report/Minh_chung_phan_cung --original ../NIR_Glucose_System/NIR_Glucose_System
```

Công cụ chỉ đọc tệp. Nó kiểm tra SHA-256 theo danh sách đi kèm, các mạng tại J1–J11, U1, các điện trở kéo lên và hai mạch RC, sau đó đối chiếu khai báo chân và địa chỉ ADS1115 trong `yolo_uno.h` với bảng trên. Thay đổi cách khai báo hằng C++ cũng có thể yêu cầu cập nhật phép kiểm tra văn bản này. Công cụ trả mã khác 0 khi thiếu hồ sơ hoặc phát hiện sai khác.

| Phép đối chiếu đã chạy trên bộ hồ sơ hiện tại | Kết quả |
| --- | --- |
| `SHA256SUMS.txt` và bản gốc | 37/37 tệp khớp danh sách. Bốn tệp KiCad và `gerber.zip` khớp bản gốc từng byte. |
| `04_Kiem_tra/doi_chieu.py` | 71/71 vị trí, 179/179 chân và 301/301 lỗ khoan khớp theo tiêu chí của chương trình. Ba bảng CSV tạo lại trùng từng byte với bản lưu. |
| `04_Kiem_tra/kiem_tra_gerber.py` | 22/22 tệp khớp giữa hai bản xuất sau chuẩn hóa. |
| `04_Kiem_tra/kiem_tra_duong_mach.py` | 3.338 đoạn mạch, 241 via, trong đó 185 via GND. |

Ba chương trình trong hồ sơ chạy riêng theo `00_Huong_dan.md`. Với `doi_chieu.py`, đặt `--out` tới thư mục mới để giữ nguyên bản lưu. Xuất lại netlist và các tệp đối chiếu cùng phiên bản nếu sửa sơ đồ hoặc PCB.

**ERC và DRC** được đọc từ các báo cáo KiCad 10.0.8 có sẵn trong `04_Kiem_tra`. Chưa chạy lại hai phép kiểm tra này. Cả hai báo cáo DRC ghi 0 vi phạm theo các quy tắc đã bật. ERC ghi 0 lỗi và **5 cảnh báo** `lib_symbol_mismatch` của LM324 tại U2. Hồ sơ `Doi_chung_U2` ghi nhận danh sách kết nối 179 chân giữ nguyên qua ba lượt đối chứng. Cần rà lại ký hiệu và thư viện khi xuất bản thiết kế tiếp theo.

## Kiểm tra trên PCB

1. Khi ngắt nguồn, kiểm tra đúng phiên bản bo, chiều đầu nối, thứ tự cáp J1/J2/J5, chân mô-đun J4/U1 và cấu hình linh kiện đã lắp.
2. Ghi điện áp hai đường nguồn, mức nghỉ và sườn tín hiệu I²C. Kiểm tra từng nhánh từ lúc khởi động, khi bật, khi chuyển kênh và khi dừng. Đo riêng sụt áp trên R1, R2 và kiểm tra nhánh J10 còn để ngỏ.
3. Đối chiếu phản hồi địa chỉ với thanh ghi U1, rồi thử ADC bằng điện áp đã biết. Ghi đồng thời điện áp J4.3, U1.7, mã ADC, cấu hình và mốc thời gian để kiểm tra đường thu và khoảng chờ sau chuyển kênh.

Các kiểm tra trên tệp chưa xác nhận dòng LED, đáp ứng quang, nhiễu, thời gian xác lập hoặc độ chính xác đo của thiết bị.
