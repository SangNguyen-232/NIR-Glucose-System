# Tái lập nghiên cứu trên máy tính

Thực hiện các lệnh dưới đây từ thư mục gốc `Project_CE`. Tệp cấu hình, dữ liệu và kết quả nằm trong `ml/`. Để biên dịch và kiểm thử trên Yolo UNO, xem [hướng dẫn firmware](../../firmware/README.md) và [quy trình kiểm thử](../TESTING.md).

## 1. Môi trường và lệnh chính

Xem [hướng dẫn Windows và Linux](../../GUIDE.md) để thiết lập môi trường. [pyproject.toml](../../pyproject.toml) ghim các phụ thuộc trực tiếp. [CI](../../.github/workflows/tests.yml) dùng Python theo [.python-version](../../.python-version). Ví dụ cài đặt trên Linux dùng Python 3.11.

```bash
python3.11 -m venv .venv
source .venv/bin/activate
python -m pip install -e '.[test]'
python tools/study/run_once.py
```

[run_once.py](../../tools/study/run_once.py) giới hạn BLAS/OpenMP ở một luồng. Chương trình tạo một bộ kết quả tạm bên trong `ml/results/`, chạy pytest một lần rồi kiểm chứng bộ đó. Các kiểm thử tích hợp đọc cùng đầu ra qua `GLUCOSE_CE_RESULTS`. Khi cả ba bước thành công, chương trình mới thay **`ml/results/run/`**. Nếu không đổi tên được bộ mới, chương trình thử khôi phục bộ cũ. Không đặt tệp cá nhân trong thư mục kết quả.

Dữ liệu đầu vào đã có sẵn. Hai ca kiểm thử đối chiếu với bản tải gốc cần cache ở mục 4. Trên Windows, nếu thiếu quyền tạo liên kết tượng trưng, ba ca kiểm tra liên kết sẽ được đánh dấu bỏ qua. Xem lý do bằng `python -m pytest -q -rs` hoặc đọc [pytest.xml](../../ml/results/run/pytest.xml).

## 2. Quy trình nghiên cứu

CSV nguồn có 393 dòng. `GroupShuffleSplit` với seed trong [cấu hình](../../ml/config/study.json) chia 273 dòng calibration thành 197 dòng/42 nhóm fit và 76 dòng/14 nhóm tune; 120 dòng/35 nhóm ngày 5 là test. Mọi nhóm cùng bộ năm nồng độ tham chiếu nằm trong cùng phần. Scaler, median nhiệt độ và hệ số chỉ học fit; không refit từ tune hoặc test.

Bốn họ OLS/Ridge/PLS1/RBF-SVR thử tổng 29 cấu hình trên tune. Điểm `Q=(RMSE+MAE+|Bias|+P90_RMSE_nhóm)/4` chọn cấu hình tốt nhất mỗi họ. Trong vùng Q không quá 5% tốt nhất, ưu tiên payload nhỏ; Q được xem là hòa trong `atol + rtol×|Qmin|`, sau đó ưu tiên ít siêu tham số và tên. Giá trị dung sai đọc từ cấu hình; OLS hiện là đại diện họ affine, gần tương đương PLS đủ ba thành phần. Đây là quy ước kỹ thuật, không phải chuẩn độ chính xác lâm sàng.

Năm mô hình gồm bốn ứng viên chính và OLS có nhiệt độ được ghi cùng [protocol.json](../../ml/results/run/protocol.json) trước khi tính các bảng test. Ứng viên nhiệt độ chỉ điền giá trị thiếu bằng median fit, không sửa CSV gốc. Đối chứng PLS toàn 4200 điểm có grid và freeze riêng; không tham gia lựa chọn mô hình ba kênh. Nhiệt độ nguồn chưa phải phép đo TMP117; nguồn không có TSL2591 hoặc LED-off để tạo thêm đặc trưng.

Tập test đã được xem trong quá trình nghiên cứu trước khi bổ sung các phân tích này. Vì thế phạm vi hiện hành là hồi cứu/thăm dò, không được gọi là xác nhận đăng ký trước. Một lần chạy mới không làm dữ liệu trở lại trạng thái chưa từng được xem.

## 3. Xác minh bộ đầu ra hiện có

```bash
python tools/study/verify_results.py
```

Verifier đọc `ml/results/run/` mặc định; không chạy lại huấn luyện hoặc toàn pipeline. Nó kiểm hash mã/đầu vào/sản phẩm, grid và quy tắc chọn, split/ID fit, các giá trị từ mô hình đã cố định, sai số, bootstrap theo nhóm, so cặp baseline, median fit, bảng SVR và đối chứng toàn phổ. Bộ kiểm chứng từ chối `python -O` và `python -OO` vì hai chế độ này vô hiệu hóa các lệnh `assert`.

[manifest.json](../../ml/results/run/manifest.json) ghi mã băm SHA-256 của tệp đầu vào, mã trong `ml/glucose_ce/`, `ml/tests/`, `tools/study/` và các sản phẩm đã tạo. Tên tệp trong manifest luôn dùng dấu `/`. Git giữ LF cho mã, cấu hình, CSV và JSON qua [.gitattributes](../../.gitattributes). Riêng `source_readme.txt` giữ nguyên từng byte của tệp tải về. Không dùng trình soạn thảo đổi xuống dòng của dữ liệu nguồn.

[verification.json](../../ml/results/run/verification.json) ghi kết quả xác minh và thống kê pytest. Tệp được đối chiếu với kết quả tính lại, không tự băm chính nó. Trên các nền tảng BLAS khác nhau, thứ tự tính tích vô hướng có thể làm thay đổi các chữ số cuối. Công cụ đối chiếu từng dự đoán với hệ số đã lưu trong dung sai số học rồi tính lại các thống kê từ chính giá trị CSV. Mã băm tệp vẫn phải khớp tuyệt đối.

## 4. Tái trích xuất dữ liệu gốc

[Metadata](../../ml/data/reference/metadata.json) ghi kích thước, MD5 và SHA-256 của từng tệp DataverseNO V2.1. Lệnh đầu tải các tệp gốc vào `ml/data/raw/`. Cả hai lệnh ghi bản trích xuất thử vào `build/`, tách riêng khỏi `ml/data/reference/`.

```bash
python tools/study/fetch_reference.py --output build/reference-check
python -m glucose_ce.spectrum_diagnostic extract --cache ml/data/raw --output build/full-spectrum-check
```

Lệnh thứ hai dùng raw cache đã xác minh. Thay `--cache` bằng vị trí khác nếu cần. `full_spectra.npz` chứa 393×4200 giá trị đo, ID, nhãn và bước sóng; [metadata toàn phổ](../../ml/data/reference/full_spectra_metadata.json) ghi hash archive/mảng, provenance và khác biệt với phương pháp bài báo. Trích xuất không loại dòng, đổi nhãn, lọc hoặc tạo dữ liệu cảm biến.

Để đối chiếu độc lập mỗi giá trị với dòng gốc, chạy hai nhóm kiểm thử sau khi đã có dữ liệu trong `ml/data/raw/`.

```bash
python -m pytest ml/tests/test_data_sources.py ml/tests/test_spectrum_diagnostic.py -q -rs -p no:cacheprovider
```

Nếu lưu ba tệp gốc ở nơi khác, đặt biến môi trường `PROJECT_CE_RAW_CACHE` trỏ đến thư mục đó trước khi chạy pytest. Khi không tìm thấy tệp, pytest ghi lý do bỏ qua các ca đối chiếu dữ liệu gốc.

## 5. Cách đọc kết quả

- [REPORT.vi.md](../../ml/results/run/REPORT.vi.md): kết luận, bảng số liệu, biểu đồ và ví dụ của cùng lần chạy.
- `algorithm_comparison.csv`, `all_tuning_candidates.csv`, `decision.json`: bằng chứng lựa chọn trên tune và dung sai hòa.
- `models/<algo>.json`: hệ số, thứ tự đầu vào, đơn vị và ID fit; `glucose_estimates_<algo>.csv`: 120 mẫu test của từng mô hình.
- `test_metrics_<algo>.json`, `uncertainty_<algo>.json`, `paired_baseline_<algo>.json`: chỉ số và bootstrap; Δ=model−baseline, âm ưu tiên mô hình. Tần suất dấu bootstrap không phải p-value.
- `worked_example_<algo>.json`, `worked_example_svr_rbf_kernel.csv`: từng phép nhân hoặc khoảng cách/kernel/dual/tích; không có script giải thích riêng cần chạy.
- `test_condition_comparison.csv`: số dòng/nhóm theo dải nồng độ và tình trạng thiếu nhiệt. Dải 70–180 mg/dL hiện chỉ có 3 dòng/1 nhóm.
- `full_spectrum/`: đối chứng toàn phổ có grid, mô hình, ước lượng, sai số và so cặp riêng; không phải tái lập nguyên weighting/CV bài báo hoặc mô hình của ba LED.

Các khoảng bootstrap chỉ điều kiện trên mô hình đã cố định, thành phần quan sát và một ngày test; chưa gồm chọn mô hình, hiệu chỉnh nhiều phép so sánh hoặc chuyển thiết bị. Payload byte không phải RAM/Flash toàn firmware hoặc số đo năng lượng.
