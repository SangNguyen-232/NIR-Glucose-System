# Các vấn đề phải xác minh trước ứng dụng phần cứng

## 1. Mức sẵn sàng hiện tại

Mô hình đã tạo được giá trị mg/dL từ AU của dataset đo bên ngoài, có đối chiếu nhãn tham chiếu và mã kiểm thử. Bộ kết quả này chưa bao gồm phép đo ghép cặp tín hiệu quang và nồng độ chuẩn trên board. Quyết định hiện hành chọn OLS làm đại diện họ hiệu chuẩn affine với dung sai hòa; PLS3 gần tương đương trên dữ liệu này. Đề xuất này dựa trên tính gọn, chưa xác nhận độ chính xác đo glucose. Sai số độc lập còn lớn, không thể dùng đầu ra cho quyết định sức khỏe hoặc khẳng định thiết bị đo đã hoạt động.

## 2. Phần cứng và đường quang

- Chốt mã LED gần 1050 nm; lấy datasheet đúng mã/lô và đo đủ tín hiệu trong vùng đáp ứng yếu của silicon. Không suy từ đáp ứng OPT101 0.45 A/W tại 650 nm sang 1050 nm.
- Xác nhận phổ phát thực tế, công suất theo dòng/nhiệt, hình học VSLY5850 góc ±3° và bố trí ba LED qua cùng chiều dài cuvette. Đo phổ tích phân và hiệu ứng tái đặt cuvette; ba cột phổ máy nghiên cứu không thay phép đo này.
- Đo dòng từng nhánh của mạch nguồn dòng dùng LM324, AO3400A, biến trở RV1–RV3 và điện trở cảm biến dòng R1–R3 (100 Ω). Kiểm tra điện áp, nhiệt và công suất ở điểm làm việc thực. Không dùng giá trị 50 mA trong Proposal làm dòng đo được.
- Xác minh điện áp nguồn, offset/độ lợi và swing OPT101 theo tải; `VS−1.3 V` là điều kiện thông số, không ngưỡng bão hòa cứng cho mọi board.
- Xác nhận PGA, cấu hình single-ended, dải analog và nhiễu thực tế ADS1115. Phân biệt bước mã 62,5 µV ở ±2,048 V khi chạy `measure` với 125 µV ở ±4,096 V khi chạy `opt101`. Cả hai thông số chỉ mô tả thang điện áp danh định.
- Xác định phiên bản Yolo UNO, Flash/PSRAM thực và tải nguồn 5 V tại J5. Kiểm tra cáp I2C4 ở J1 và thứ tự hai dây tín hiệu J2 theo [cấu hình firmware](../../firmware/README.md). J3 đang để hở nên cần xác nhận nhánh J10 tắt khi đo.
- Mặc dù đã có ứng viên dùng nhiệt độ metadata nguồn, chưa xác nhận phép đo TMP117: cần đo vị trí cảm biến có phản ánh nhiệt dung dịch hay không. Kiểm tra đáp ứng TSL2591 với ánh sáng lọt, vị trí che chắn và độ trễ tích phân. Không dùng lux hoặc nhiệt độ như glucose tham chiếu.

## 3. Dữ liệu cần thu và hiệu chuẩn lại

Chuẩn bị dung dịch glucose nước cất theo phạm vi Proposal, ghi khối lượng/thể tích/dung sai, chiều dài cuvette, nhiệt độ và thành phần. Cần nhãn nồng độ có bất định rõ ràng; nếu chuyển sang mẫu sinh học phải có thiết kế, chuẩn tham chiếu và phê duyệt phù hợp riêng. Không lấy dữ liệu in-vitro PBS để tuyên bố nồng độ đường huyết người.

Thu nhiều lần pha độc lập, nhiều ngày, nhiều cuvette và điều kiện dự định dùng; thứ tự đo cần tránh nồng độ trùng với trôi nhiệt/thời gian. Cần bao phủ dải ứng dụng thực, đặc biệt vùng nồng độ thấp nơi mô hình hiện tại lệch lớn. Giữ ID lần pha và ngày đo để tách calibration/tune/test theo đơn vị độc lập, không chia ngẫu nhiên từng phép lặp.

Định nghĩa đầu vào quang học và cơ số logarithm một cách kiểm chứng. Học lại hệ số từ đặc trưng phần cứng thực; chưa có cơ sở chuyển thẳng hệ số AU sang ADC count/volt. Đánh giá lại cả bốn ứng viên bằng một test phần cứng mới, chỉ sau khi quy tắc và mô hình đã đóng băng. Không quay lại dùng test tham chiếu hiện tại để tinh chỉnh nhằm công bố cải thiện độc lập.

## 4. Triển khai và tiêu chí xác minh tiếp theo

Port hàm toán học đã hiệu chuẩn vào MCU, kiểm tra tương đương float32 trên vector chuẩn, đo Flash, stack/heap, thời gian một suy luận và năng lượng theo chế độ LED/ADC/MCU thực. Payload hệ số không bao gồm mã chương trình hay bộ đệm; benchmark Python không phải thời gian trên ESP32-S3. Đo cả độ trôi dài hạn và ảnh hưởng nguồn/nhiệt/quang, không chỉ tốc độ CPU.

Thực hiện đánh giá độc lập nhiều ngày và báo cáo MAE/RMSE/Bias/MARD với số mẫu và bất định phù hợp. Tiêu chí chấp nhận độ chính xác cần thống nhất cho mục tiêu nghiên cứu in-vitro trước đo; nghiên cứu hiện tại chưa đưa ra chuẩn lâm sàng hoặc tiêu chí đạt thiết bị. Nếu không cải thiện rõ so baseline và chưa chứng minh độ chọn lọc glucose, cần xem lại khả năng nhận dạng của ba kênh trước khi tuyên bố tính khả thi đo thực tế.

Firmware đã có lệnh kiểm tra cảm biến và thu một khung dữ liệu thô. Vẫn cần thực hiện các bước xác minh trên mạch và xác lập quy trình hiệu chuẩn, lọc và kiểm soát chất lượng.

Bằng chứng hiện hành và kết quả bootstrap theo cặp nằm trong [báo cáo](../../ml/results/run/REPORT.vi.md). Đối chứng toàn phổ có đầu vào rộng hơn phần cứng dự kiến, chưa phải bằng chứng ba LED hoặc detector của Proposal đủ chọn lọc glucose.
