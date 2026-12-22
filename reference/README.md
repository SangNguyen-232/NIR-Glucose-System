# Phân tích ngoại tuyến trên phổ DataverseNO

Thư mục này lưu nghiên cứu Python độc lập với quá trình biên dịch firmware. [Bộ dữ liệu của S. S. Fuglerud](https://doi.org/10.18710/NSHFAK) (DataverseNO 2.1, CC0) gồm 393 phổ dung dịch glucose và các chất gây nhiễu trong đệm PBS. [Mô tả của tác giả](ml/data/reference/source_readme.txt) nêu thiết bị, điều kiện thu và các biến.

Đầu vào là độ hấp thụ (AU) do máy quang phổ nguồn xuất ra. Nhãn là nồng độ dung dịch đã pha. **Không áp hệ số này lên mã ADC hoặc điện áp của mạch NIR.** Kết quả chỉ đánh giá dữ liệu nguồn, chưa xác nhận khả năng đo của PCB.

## Chạy lại

Đứng tại `Project_CE/reference/`, dùng môi trường ảo Python 3.11. Cài các phiên bản trong [pyproject.toml](pyproject.toml) một lần, sau đó có thể chạy nghiên cứu ngoại tuyến.

```sh
python -m pip install -e ".[lint]"
python tools/study/run_once.py
python tools/study/verify_results.py
python -m ruff check ml/glucose_ce tools/study
python -m ruff format --check ml/glucose_ce tools/study
```

[Trình chạy](tools/study/run_once.py) tạo kết quả tạm và chạy [kiểm chứng độc lập](tools/study/verify_results.py) trước khi thay bộ kết quả cục bộ trong `ml/results/run/`. Đọc `REPORT.vi.md` để xem sai số, `manifest.json` để truy vết mã và dữ liệu, `verification.json` để xem kết quả đối chiếu. Các tệp này được tạo tại chỗ và không lưu vào Git.

[Bản trích ba bước sóng](ml/data/reference/samples.csv), [phổ đầy đủ](ml/data/reference/full_spectra.npz) và [thông tin kiểm tra nguồn](ml/data/reference/metadata.json) đã có sẵn. Nếu cần tải lại dữ liệu gốc để đối chiếu, dùng `python tools/study/fetch_reference.py --output local/extraction` trước khi chạy nghiên cứu. Lệnh này ghi bản trích vào thư mục riêng.

## Cách đọc kết quả

- [Cấu hình](ml/config/study.json) so sánh OLS, Ridge, PLS và SVR-RBF ở 850, 940 và 1050 nm. Cùng một thành phần dung dịch chỉ thuộc một tập. Mô hình học từ 197 dòng fit, chọn cấu hình trên 76 dòng tune, rồi đánh giá 120 dòng test.
- Mốc so sánh là trung bình nhãn của tập fit. Khoảng bootstrap ghép cặp lấy lại nguyên nhóm thành phần trên tập test. Dữ liệu test chỉ đến từ một ngày và đã được xem trước khi điều chỉnh quy tắc xử lý hòa điểm. Đây là phân tích hồi cứu.
- Nhiệt độ ghi trong dữ liệu nguồn và PLS trên toàn bộ 4.200 bước sóng được đánh giá riêng. Cả hai phép phân tích đều nằm ngoài quy trình chọn mô hình ba bước sóng.
