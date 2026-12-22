# Hiệu chuẩn và kiểm tra mô hình NIR

Mã Python trong [glucose_ce](glucose_ce/) phân tích dữ liệu tham chiếu của DataverseNO. Tất cả lệnh dưới đây chạy ở thư mục gốc `Project_CE`, sau khi [cài môi trường](../GUIDE.md). Dùng `.\.venv\Scripts\python.exe` thay cho `python` nếu chưa kích hoạt môi trường trên Windows.

## Đầu vào và đầu ra

| Trường | Ý nghĩa |
| --- | --- |
| `a850`, `a940`, `a1050` | Độ hấp thụ quang AU theo đúng tên cột. Thiết bị nguồn chưa chỉ rõ cơ số logarit |
| `temperature_c` | Nhiệt độ do thiết bị nguồn ghi, chỉ dùng với `ols_temperature`. Khi thiếu, dùng trung vị đã học trên tập fit |
| `sample_id`, `group_id` | Mã mẫu và nhóm có cùng thành phần. Dùng để truy vết và chia tập |
| `glucose_mg_dl` | Nhãn tham chiếu để hiệu chuẩn và tính sai số. Không cần cho lệnh `predict` |
| `estimated_glucose_mg_dl` | Ước lượng trên dữ liệu tham chiếu. Các giá trị âm được giữ để đánh giá sai số |

## Các bước nghiên cứu

1. [data.py](glucose_ce/data.py) kiểm tra hàng dữ liệu và chia theo nhóm. Trong 393 mẫu có 197 mẫu fit, 76 tune và 120 test.
2. [models.py](glucose_ce/models.py) và [study.py](glucose_ce/study.py) so sánh 29 cấu hình OLS, Ridge, PLS và RBF-SVR. Chỉ tập fit được dùng để học hệ số. Quy tắc chọn trên tune nằm trong [study.json](config/study.json).
3. [temperature.py](glucose_ce/temperature.py) hiệu chuẩn OLS có nhiệt độ. [spectrum_diagnostic.py](glucose_ce/spectrum_diagnostic.py) dùng toàn bộ 4.200 bước sóng làm đối chứng. Cả hai phân tích này đứng ngoài quyết định chọn mô hình ba kênh.
4. [metrics.py](glucose_ce/metrics.py) và [paired.py](glucose_ce/paired.py) tính sai số và khoảng bootstrap theo nhóm thành phần. [report.py](glucose_ce/report.py) tạo báo cáo và hai biểu đồ.

## Dùng mô hình đã lưu

```bash
python -m glucose_ce predict --model ml/results/run/models/ols.json --input ml/data/reference/samples.csv --out local/predictions.csv
```

Lệnh này áp dụng hệ số có sẵn cho cả 393 dòng, hữu ích để kiểm tra định dạng. **Chỉ 120 dòng test** trong [bảng đánh giá OLS](results/run/glucose_estimates_ols.csv) được dùng để báo cáo hiệu năng trên tập test. Lệnh từ chối ghi đè tệp đã có. Muốn chạy lại, chọn tên đầu ra mới.

```bash
python -m glucose_ce run --out local/study
python tools/study/verify_results.py --results local/study
```

Hai lệnh trên tạo và kiểm tra một bộ kết quả riêng, không gọi pytest. Thư mục đích phải mới hoặc rỗng. Để cập nhật cả [kết quả chính thức](results/run/) và biên bản kiểm thử, dùng `python tools/study/run_once.py`.

Xem thêm [thuật toán](../docs/study/ALGORITHMS.md), [dữ liệu](../docs/study/DATASET.md), [hướng dẫn tái lập](../docs/study/REPRODUCIBILITY.md) và [các kiểm thử](tests/).
