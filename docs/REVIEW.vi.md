# Đối chiếu Project_CE với IoT-Env-Monitor ngày 19/12/2026

> **Hồ sơ lịch sử.** Các số liệu dưới đây được ghi trước khi tách firmware theo lớp và chuyển dữ liệu nghiên cứu vào `ml/`. Liên kết trỏ đến vị trí hiện hành để tra cứu. Xem [kiến trúc](ARCHITECTURE.md) và [hướng dẫn kiểm thử](TESTING.md) cho phiên bản đang làm việc.

Đợt rà soát ngày 19/12/2026 dùng cây làm việc `Project_CE` trên nhánh `update`, nền Git `1018013`. Phạm vi gồm cả firmware và tài liệu chưa commit tại thời điểm bắt đầu. Dự án mẫu là `IoT-Env-Monitor` trên nhánh `project_linux`, bản `8a9c553`. Các phép kiểm thử dưới đây áp dụng cho Project_CE trên Windows.

## Cách áp dụng cấu trúc mẫu

| Hạng mục | IoT-Env-Monitor | Project_CE sau rà soát |
| --- | --- | --- |
| Mã thiết bị | Header trong `firmware/include`, triển khai trong `firmware/src` | Ở lần rà soát này, `main.cpp` điều phối, `nir_board.cpp` phụ trách phần cứng và `serial_protocol.cpp` xử lý lệnh cùng JSON. Hiện có thể tra cứu [ứng dụng](../firmware/src/app/), [trình điều khiển](../firmware/src/drivers/), [giao tiếp phần cứng](../firmware/src/hal/) và [giao thức Serial](../firmware/src/protocol/serial_protocol.cpp) |
| Biên dịch | PlatformIO ở thư mục gốc, bo Yolo UNO tùy chỉnh | Dùng cùng cấu hình bo, USB CDC, ArduinoJson và NeoPixel. Giữ tự nhận cổng COM và bộ lọc Serial của Project_CE |
| Học máy | `ml/`, Python 3.12, TinyML cho quạt | [ml/](../ml/) dùng Python 3.11, giữ phiên bản NumPy, SciPy, scikit-learn và Matplotlib của nghiên cứu |
| Công cụ | `tools/device/` phục vụ thiết bị | [tools/study/](../tools/study/) phục vụ nghiên cứu. Giữ [yolo.ps1](../firmware/yolo.ps1) để các lệnh Windows hiện có tiếp tục hoạt động |
| Định dạng | UTF-8, LF, 4 dấu cách cho C++ và Python, 2 cho JSON và YAML | [.editorconfig](../.editorconfig), [Ruff](../pyproject.toml), [clang-format](../firmware/.clang-format) và [quy tắc Git](../.gitattributes) |
| Tài liệu | README, GUIDE và hướng dẫn từng thành phần | [Tổng quan](../README.md), [hướng dẫn](../GUIDE.md), [mô hình](../ml/README.md), [firmware](../firmware/README.md) |
| Dịch vụ và lưu trữ | Node.js, PostgreSQL, Docker và gateway | Dự án NIR hoạt động qua Serial và tệp cục bộ. Ba thư mục nghiên cứu trước đây đặt ở thư mục gốc, nay là [ml/config/](../ml/config/), [ml/data/](../ml/data/) và [ml/results/](../ml/results/) |

## Lỗi đã tái hiện và cách kiểm tra

| Vấn đề | Thay đổi | Bằng chứng |
| --- | --- | --- |
| Git đổi LF thành CRLF trên Windows khiến CSV và mã nguồn lệch SHA-256 | Quy định LF, giữ nguyên byte của `source_readme.txt`, dùng dấu `/` trong manifest | [Kiểm tra dữ liệu](../ml/tests/test_data_sources.py) và [manifest](../ml/results/run/manifest.json) |
| Nén cùng mảng phổ trên Windows tạo 4 byte khác trong thông tin ZIP | Cố định hệ tạo ZIP theo bản lưu gốc | [Kiểm tra NPZ có và không có cache](../ml/tests/test_spectrum_diagnostic.py) |
| Chạy lại xóa bộ kết quả cũ trước khi kiểm tra đầu vào | Chỉ công bố sau khi kiểm thử và xác minh. Khôi phục bản trước nếu đổi tên thất bại | [Mô phỏng lỗi tại ba bước](../ml/tests/test_tools.py) |
| CSV cột trùng, hàng bị cắt, BOM và tham số mô hình sai kích thước | Kiểm tra cấu trúc và giá trị hữu hạn trước khi xuất. Xử lý SVR có 0 vector hỗ trợ | [CLI](../ml/tests/test_cli.py) và [mô hình](../ml/tests/test_models.py) |
| Nhãn nhóm trống, NaN hoặc mẫu lặp có thể làm sai cách chia nhóm | Dùng chung kiểm tra nhãn, phép lấy mẫu bootstrap và kiểm tra phân tập | [Chỉ số](../ml/tests/test_metrics.py), [so cặp](../ml/tests/test_paired.py) và [toàn phổ](../ml/tests/test_spectrum_diagnostic.py) |
| GPIO có thể đổi trạng thái trong lúc đo hoặc sau khi dừng | Kiểm tra mức chân ở các pha đo và khi chờ. Hủy khung lỗi. Giữ JSON gốc khi trạng thái LED mâu thuẫn | [Mô phỏng GPIO/I²C](../firmware/test/host/test_nir_board.cpp) và [Serial Monitor](../firmware/test/host/test_monitor_input.py) |

## Kết quả tại thời điểm rà soát

- Trước khi sửa, pytest trên bản lưu Windows có 118 ca đạt, 5 thất bại, 11 lỗi khi chuẩn bị và 1 ca bỏ qua. Bộ xác minh dừng ở mã băm tệp cấu hình nghiên cứu, nay đặt tại [ml/config/study.json](../ml/config/study.json).
- Sau khi sửa và có đủ ba tệp nguồn DataverseNO, pytest ghi 170 ca đạt và 3 ca bỏ qua vì tài khoản Windows thiếu quyền tạo liên kết tượng trưng. Bộ xác minh đã chạy độc lập. Thử lại trên bản lấy ra qua Git không mang cache thô có thêm hai ca bỏ qua, đúng với điều kiện kiểm thử.
- Cả 393 dòng giữ nguyên phân tập. Đối chiếu theo ID của 120 mẫu test trên năm mô hình và một đối chứng toàn phổ, chênh lệch tuyệt đối lớn nhất trong 720 dự đoán so với bộ đã lưu trước sửa là khoảng `7,05 × 10⁻¹¹ mg/dL`. Kết quả lựa chọn vẫn là OLS. Tệp hệ số và mã băm có thể đổi khi tính lại trên nền tảng khác.
- Kiểm thử C++ và 17 ca Serial Monitor đạt. PlatformIO biên dịch thành công cho `yolo_uno`, dùng 19.052 byte RAM và 291.297 byte Flash theo báo cáo build. Đã tạo lại `compile_commands.json`.
- [CI](../.github/workflows/tests.yml) có kiểm tra Python trên Windows và Ubuntu, kiểm thử firmware và build trên Ubuntu. Chưa chạy workflow từ xa. Chưa nạp firmware hay kiểm tra điện, quang và đấu dây trên bo thật. Xem [kế hoạch kiểm chứng phần cứng](hardware/HARDWARE_READINESS.md).

Khi cần đối chiếu với bộ kết quả mới nhất, mở [thống kê pytest](../ml/results/run/pytest.xml), [kết quả xác minh](../ml/results/run/verification.json) và [quyết định lựa chọn](../ml/results/run/decision.json).
