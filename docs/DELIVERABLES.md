# Đối chiếu sản phẩm hiện hành

## Phần mềm nhúng và tài liệu mạch

| Nội dung | Tệp liên quan |
| --- | --- |
| Kiến trúc và mã nguồn | [Kiến trúc](ARCHITECTURE.md), [điểm vào](../firmware/src/main.cpp), [cấu hình bo](../firmware/include/board/yolo_uno.h) |
| Biên dịch và giao tiếp Serial | [Cấu hình PlatformIO](../platformio.ini), [hướng dẫn Yolo UNO](../firmware/README.md) |
| Sơ đồ và tín hiệu | [Báo cáo mạch](hardware/Report.pdf), [sơ đồ kết nối](hardware/So-do-ket-noi-Yolo-UNO-NIR.pdf), [đồ thị OPT101](hardware/opt101-drift-681.html) |
| Kiểm thử trên máy tính | [Công cụ chạy kiểm thử](../tools/firmware/check.py), [mô phỏng GPIO và I²C](../firmware/test/host/), [tích hợp lệnh USB](../firmware/test/integration/test_serial_usb.cpp) |
| Phạm vi kiểm chứng | [Quy trình kiểm thử](TESTING.md) và [kế hoạch kiểm chứng trên mạch](hardware/HARDWARE_READINESS.md) |

## Nghiên cứu thuật toán trên máy tính

Kết quả nghiên cứu nằm trong `ml/results/run/`. [Báo cáo tổng hợp](../ml/results/run/REPORT.vi.md) giải thích các số liệu và giới hạn. Xem [hướng dẫn tái lập](study/REPRODUCIBILITY.md) để kiểm chứng hoặc chạy lại.

| Sản phẩm | Bằng chứng hiện có |
| --- | --- |
| 1. Phạm vi nghiên cứu | [SCOPE.md](SCOPE.md), [yêu cầu gốc](REQUIREMENTS.vi.md), [cấu hình](../ml/config/study.json) |
| 2. Datasheet và nguồn khoa học | [SOURCES.md](SOURCES.md), [HARDWARE.md](hardware/HARDWARE.md), mục `hardware`/`sources` trong cấu hình |
| 3. Dataset và provenance | [DATASET.md](study/DATASET.md), [metadata](../ml/data/reference/metadata.json), [metadata toàn phổ](../ml/data/reference/full_spectra_metadata.json), CSV/NPZ nguồn |
| 4. Phân tích bốn ứng viên | [ALGORITHMS.md](study/ALGORITHMS.md), [kiến thức](study/KNOWLEDGE_GUIDE.vi.md) |
| 5. Mã và kiểm thử | [ml/glucose_ce/](../ml/glucose_ce/), [ml/tests/](../ml/tests/), [pytest.xml](../ml/results/run/pytest.xml) |
| 6. So sánh và lựa chọn | [all_tuning_candidates.csv](../ml/results/run/all_tuning_candidates.csv), [algorithm_comparison.csv](../ml/results/run/algorithm_comparison.csv), [decision.json](../ml/results/run/decision.json) |
| 7. Áp dụng mô hình đã đóng băng | [models.predict_export](../ml/glucose_ce/models.py), [study.py](../ml/glucose_ce/study.py), [hệ số từng mô hình](../ml/results/run/models/), [protocol.json](../ml/results/run/protocol.json) |
| 8. Nồng độ glucose đầu ra | [Ví dụ OLS](../ml/results/run/glucose_estimates_ols.csv) và [phép tính theo từng bước](study/WORKED_EXAMPLE.vi.md). Mỗi tệp có 120 ước lượng test, đơn vị mg/dL, nguồn, đầu vào, mã băm mô hình, sai số và trạng thái |
| 9. Biểu đồ và phân tích | [REPORT.vi.md](../ml/results/run/REPORT.vi.md), [dự đoán test](../ml/results/run/all_test_predictions.png), [so cặp](../ml/results/run/paired_baseline.png) |
| 10. Kiểm chứng nguồn và tính toán | [verify_results.py](../tools/study/verify_results.py), [manifest.json](../ml/results/run/manifest.json), [verification.json](../ml/results/run/verification.json), pytest XML |
| 11. Kết luận và giới hạn | [OLS và PLS3 gần tương đương](../ml/results/run/test_comparison.csv). Sai số còn lớn và chưa xác nhận ích lợi ba kênh |

Ứng viên nhiệt độ và đối chứng toàn phổ có đầu ra riêng trong cùng bộ kết quả. Chúng không được gọi là xác nhận đăng ký trước hoặc phép đo TMP117/phần cứng. Không còn yêu cầu chạy một script lịch sử hoặc giữ nhiều bộ kết quả để thực hiện nghiên cứu hiện hành.
