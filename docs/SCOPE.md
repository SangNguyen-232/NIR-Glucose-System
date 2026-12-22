# Phạm vi và cấu trúc hiện hành

## 1. Tài liệu nền tảng và cấu hình thực thi

[Proposal.md](Proposal.md) và [REQUIREMENTS.vi.md](REQUIREMENTS.vi.md) lưu yêu cầu ban đầu. Dự án có hai phần chạy độc lập.

| Phần | Chức năng và tài liệu |
| --- | --- |
| [Firmware Yolo UNO](../firmware/README.md) | Thu tín hiệu trên mạch NIR_Glucose_System và giao tiếp qua Serial. Xem [kiến trúc phần mềm nhúng](ARCHITECTURE.md), [kiểm thử](TESTING.md) và [hồ sơ phần cứng](hardware/HARDWARE.md). |
| [Nghiên cứu trên máy tính](../ml/README.md) | Đánh giá thuật toán với dữ liệu tham chiếu theo [cấu hình](../ml/config/study.json). Xem [hướng dẫn tái lập](study/REPRODUCIBILITY.md) và [báo cáo](../ml/results/run/REPORT.vi.md). |

Đối tượng vẫn là dung dịch in-vitro trong cuvette, đo truyền qua. Nghiên cứu dùng ba bước sóng gần 850/940/1050 nm. Mạch KiCad ghi LED1 940 nm, LED2 850 nm, LED3 NIR và sáu MOSFET AO3400A. Cần xác nhận mã và bước sóng LED3 trên thiết bị. Xem [HARDWARE.md](hardware/HARDWARE.md) để đối chiếu với Proposal.

## 2. Thu dữ liệu trên mạch

Trên mạch có ADS1115 và OPT101, [firmware](../firmware/README.md) có thể đo nền và hai nhánh LED 940 nm, 850 nm. Lệnh `optavg` lấy tám mẫu cho từng trạng thái. Lệnh `measure` thu thêm tín hiệu tham chiếu AIN1, nhiệt độ và ánh sáng nền khi đã nối đủ J6 (TMP117), J7 (TSL2591) và J11 (tham chiếu). J3 chưa nối nên không có phép đo LED3. Dữ liệu hai kênh chưa được hiệu chuẩn thành độ hấp thụ hoặc nồng độ và chưa đủ đầu vào cho mô hình ba bước sóng. Gói [glucose_ce](../ml/glucose_ce/) chỉ xử lý dữ liệu tham chiếu. Bộ lọc hiển thị Serial thuộc [firmware](../firmware/monitor/filter_led_status.py).

## 3. Nghiên cứu trên máy tính

1. Dùng dữ liệu đo bên ngoài có provenance/checksum; giữ toàn bộ 393 dòng và phân biệt thông số hãng với mẫu glucose.
2. So sánh 29 cấu hình của OLS/Ridge/PLS1/RBF-SVR trên cùng fit/tune; scaler chỉ học fit và các phép lặp cùng thành phần giữ chung nhóm.
3. Chọn cách triển khai đại diện trên tune, dùng dung sai hòa và payload; hiện là OLS của họ affine, gần tương đương PLS3. Đây là đề xuất kỹ thuật, chưa xác nhận khả năng đo glucose hữu ích.
4. Đóng băng và xuất 120 ước lượng test, sai số, bootstrap nhóm, so cặp baseline và worked example cho từng phương pháp.
5. Thử thêm OLS có nhiệt độ nguồn với median fit-only và đối chứng PLS toàn phổ. Chúng là thăm dò, không được đưa vào lựa chọn bốn họ ba kênh.
6. Chạy nghiên cứu một lượt và pytest một lượt bằng [run_once.py](../tools/study/run_once.py); giữ một bộ kết quả, test XML và receipt kiểm chứng trong `ml/results/run/`.

StandardScaler và median nhiệt độ là các bước trong hiệu chuẩn thống kê. Phân tích độ lượng tử hóa chỉ là phép tính có điều kiện.

Nhiệt độ metadata nguồn không phải số đọc TMP117. Dataset không chứa TSL2591, lux hay điện áp LED-off; không tự tạo các đại lượng này. Đối chứng 4200 bước sóng chỉ khảo sát thông tin trong dữ liệu nguồn, không thay BOM hoặc tái triển khai weighting/CV của bài báo.

## 4. Trạng thái kết luận

Bản hiện hành không phụ thuộc receipt, mã hoặc kết quả lịch sử để thực thi; tất cả mô hình được học từ dữ liệu đầu vào trong lần chạy hiện tại. Giữ một bộ kết quả không làm mất thực tế rằng test này đã được xem trước khi thiết kế các bổ sung: kết luận nhiệt độ/toàn phổ là hồi cứu và thăm dò.

Bộ kết quả nghiên cứu chưa bao gồm số đo từ board hoặc kiểm chứng năng lượng. PBS+các chất gây nhiễu, cuvette 1 mm và máy quang phổ nguồn khác nước cất/chiều dài chưa chốt của Proposal và tích phân phổ ba LED. Những việc cần làm trên thiết bị thật nằm ở [HARDWARE_READINESS.md](hardware/HARDWARE_READINESS.md). Không xem việc mã chạy đúng là bằng chứng độ chính xác thiết bị hoặc đo người.
