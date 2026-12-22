# Giải thích từ dữ liệu đo đến glucose ước lượng

**Mẫu `test-0001`** có nồng độ tham chiếu 450,39 mg/dL. Với ba giá trị hấp thụ quang từ máy quang phổ nguồn, OLS ước lượng 492,55 mg/dL, cao hơn tham chiếu khoảng 42,16 mg/dL. Có thể kiểm tra kết quả này bằng [phép tính đã xuất](../../ml/results/run/worked_example_ols.json) hoặc đoạn Python ở mục 14.

## 1. Dữ liệu, linh kiện và hệ số hiệu chuẩn

| Nguồn | Vai trò |
| --- | --- |
| [Datasheet](../hardware/DATASHEET_GUIDE.vi.md) | Mô tả bước sóng, phổ phát, độ lợi, thang ADC, nguồn và bộ nhớ. Các thông số này giúp xem xét khả năng chuyển mô hình sang thiết bị. |
| [DataverseNO V2.1](https://doi.org/10.18710/NSHFAK), CC0 | Cung cấp ba đầu vào quang học theo quy ước AU của thiết bị nguồn và nhãn nồng độ. [Bài báo của Fuglerud và cộng sự](https://onlinelibrary.wiley.com/doi/full/10.1002/jbio.202000450) mô tả điều kiện thực nghiệm. |
| [Mô hình OLS](../../ml/results/run/models/ols.json) | Lưu hệ số chặn và ba trọng số học từ tập fit. Khi suy luận, mô hình chỉ nhận ba đầu vào cùng quy ước AU. |

## 2. Vì sao minh họa bằng OLS

[Quyết định hiện hành](../../ml/results/run/decision.json) chọn **OLS** làm đại diện của họ affine ba kênh. OLS và PLS1 với ba thành phần đạt điểm gần như trùng nhau trên tập tune và cùng dùng 16 byte hệ số float32. Quy tắc hòa ưu tiên OLS vì mô hình này có ít siêu tham số hơn. Đề xuất vẫn mang tính thăm dò do tập test đã từng được xem trước khi bổ sung quy tắc hòa.

Mục 7 và 9 giải thích thêm cách PLS1 tạo kết quả tương đương. Phép tính OLS trực tiếp nằm ở mục 10. Để xem đủ bốn ứng viên OLS, Ridge, PLS1 và RBF-SVR, đọc [hướng dẫn thuật toán](KNOWLEDGE_GUIDE.vi.md).

## 3. Mẫu thực nghiệm được minh họa

Lấy **mẫu đầu tiên của tập test** theo thứ tự nguồn, không chọn theo sai số:

- ID `test-0001`; file `ValidationData.txt`, dòng 2 tính cả header.
- Ngày đo nguồn 5, run 4, cuvette 4; nhiệt độ metadata khoảng 36.9°C.
- Dung dịch PBS có glucose và chất gây nhiễu; không phải máu người và không phải phép đo từ board Proposal.
- Đầu vào AU: `A850=0.019665002822876`, `A940=0.0270817577838898`, `A1050=0.0243116617202759`.
- Glucose tham chiếu `25 mmol/L`; giá trị này **chỉ được mở để tính sai số**, không đưa vào hàm dự đoán mẫu test.

Nguồn dùng máy NIR Systems XDS và cuvette 1 mm, băng thông thiết bị 8.75 nm, bước lưới phổ 0.5 nm. Không giả rằng ba AU đó là điện áp OPT101. Nguồn chưa ghi rõ cơ số logarithm, nên giữ nguyên quy ước AU khi hiệu chuẩn; không suy ngược điện áp hoặc mã ADC.

## 4. Bước 1 — kiểm tra nguồn và trích đặc trưng

Tải ba file gốc từ API DataverseNO theo ID đã ghim trong `ml/data/reference/metadata.json`. Kiểm byte length, MD5 của kho và SHA256; sau đó đọc UTF-16/tab, kiểm chín cột metadata và toàn bộ 4200 bước sóng 400–2499.5 nm. Lấy đúng các cột tiêu đề `850`, `940`, `1050`, không lấy glucose hoặc chất gây nhiễu làm predictor. Giữ nguyên mọi dòng nguồn; các cột export rỗng được kiểm tra trước khi bỏ.

[Công cụ trích xuất](../../tools/study/fetch_reference.py) thực hiện các bước này. [CSV gọn](../../ml/data/reference/samples.csv) có 393 dòng và mã SHA-256 `a372411aff6fc88d7f43c1a4f31ed7095ae2ebb41083550e074d78285e74d579`. Đối chiếu ba giá trị AU của `test-0001` trong CSV này với [bảng dự đoán OLS](../../ml/results/run/glucose_estimates_ols.csv).

## 5. Bước 2 — tạo biến đích mg/dL và chia tập

Khối lượng mol glucose 180.156 g/mol = 180.156 mg/mmol; 1 L = 10 dL. Vì vậy:

`y_mg/dL = y_mmol/L × 180.156 / 10 = y_mmol/L × 18.0156`.

Nguồn khối lượng mol: [NIST SP260-253, mục 4](https://nvlpubs.nist.gov/nistpubs/SpecialPublications/NIST.SP.260-253.pdf). NIST chỉ hỗ trợ đổi đơn vị, không cung cấp mẫu thực thi của ví dụ.

273 dòng calibration nguồn được chia theo nhóm cùng bộ năm nồng độ tham chiếu: **197 dòng/42 nhóm fit**, **76 dòng/14 nhóm tune**. Tập test nguồn **120 dòng/35 nhóm**, đo ngày 5 và pha riêng, được giữ để đánh giá sau đóng băng. Các nhóm không giao nhau; không chia riêng các phép lặp cùng thành phần vào fit và tune. Seed là 20261030.

Ma trận fit `X_fit` có kích thước `197×3`; vector nhãn `y_fit` có 197 số mg/dL. Học mô hình chỉ từ cặp dữ liệu này. `test-0001` không nằm trong 197 ID fit; tham chiếu 25 mmol/L của nó không tham gia học hoặc chọn mô hình.

## 6. Bước 3 — học phép chuẩn hóa từ fit

Với kênh j, tính `μj=mean(X_fit[:,j])`, `sj=sqrt(mean((X_fit[:,j]−μj)²))`. StandardScaler dùng mẫu số n, tức ddof=0. Đầu vào được đổi thành `zj=(Aj−μj)/sj`.

Giá trị đã tái tính từ đúng 197 dòng:

```text
μ = [0.021123336051321277,
     0.028489210732697230,
     0.025634412232994428]

s = [0.0016656260246562596,
     0.0016405621730249914,
     0.0015800770168172794]
```

Ví dụ kênh 850 nm:

`z850=(0.019665002822876−0.021123336051321277)/0.0016656260246562596 = −0.8755466154212117`.

Tương tự, mẫu test có:

`z=[−0.8755466154212117, −0.8579089363082543, −0.8371430624204135]`.

Đây là phép đổi tọa độ số học trong hồi quy, không phải lọc nhiễu tín hiệu. Tham số μ/s không được tính lại từ mẫu test.

## 7. Bước 4 — học hệ số từ tập fit

### OLS

Mô hình OLS tìm hệ số chặn `b` và ba trọng số `w` để giảm tổng bình phương các phần dư trên 197 mẫu fit. [Mã hiệu chuẩn](../../ml/glucose_ce/models.py) dùng `StandardScaler` và `LinearRegression`. Với tọa độ chuẩn hóa `zj = (Aj − μj)/sj` và trọng số `βj`, hàm học được có dạng `ŷ = b_z + Σj βj zj`. Quy về đơn vị đầu vào ban đầu, ta có `wj = βj/sj` và `b = b_z − Σj wj μj`. Mục 10 trình bày phép tính bằng hệ số đã gộp.

### Đối chiếu với PLS1 đủ ba thành phần

PLS tìm các tổ hợp tuyến tính của ba đặc trưng có liên hệ hiệp phương sai với nhãn glucose. Trung bình nhãn fit là `ȳ=416.82794314720815 mg/dL`. Pipeline hiện dùng `StandardScaler` ở X rồi `PLSRegression(n_components=3,scale=False)`: Y được tâm hóa, không chuẩn hóa về độ lệch chuẩn 1.

Với một biến đích, có thể mô tả lần lượt ba thành phần bằng:

```text
Khởi tạo E1 = Z_fit − mean(Z_fit), f1 = y_fit − ȳ.
Cho k = 1,2,3:
    wk = normalize(Ekᵀ fk)
    tk = Ek wk
    pk = Ekᵀ tk / (tkᵀ tk)
    qk = fkᵀ tk / (tkᵀ tk)
    Ek+1 = Ek − tk pkᵀ
    fk+1 = fk − tk qk
```

`normalize(v)=v/||v||₂`; dấu của hướng có thể được quy ước lại mà không đổi dự đoán. `wk` là hướng trọng số, `tk` là điểm thành phần trên các mẫu fit, `pk` là loading của X và `qk` là loading của glucose. Bước trừ phần đã biểu diễn gọi là deflation; thành phần sau học quan hệ còn lại. Nguồn phương pháp: [scikit-learn cross decomposition 1.2.2](https://scikit-learn.org/1.2/modules/cross_decomposition.html). Công thức này giải thích nguồn gốc các hệ số; không thực hiện các phép fit lại trên mẫu test.

Ghép W/P và dùng `R=W(PᵀW)⁺` để chiếu mẫu mới từ tọa độ Z ban đầu. Tệp [worked_example_pls.json](../../ml/results/run/worked_example_pls.json) ghi phép tính theo hệ số affine đã gộp. Để giải thích bước chiếu bên trong PLS, dưới đây là R và q tính lại từ tập fit, đã làm tròn.

```text
R = [[ 0.622810836517082, -0.375666334440043,  0.717125801228679],
     [ 0.632519870244136, -0.447334339345764, -0.697133334711650],
     [ 0.460462024125804,  0.823264958058129, -0.019980473733591]]

q = [-13.293342928854225,
      2432.9823916510827,
      78.52292790722541]
```

Mỗi cột R kết hợp **cả ba bước sóng**. Phép chiếu còn trừ trung bình Z của tập fit, rất gần 0 sau khi chuẩn hóa.

## 8. Bước 5 — chọn cấu hình trên tune, đóng băng mô hình

Cả [29 cấu hình](../../ml/results/run/all_tuning_candidates.csv) của bốn họ đều được chấm trên cùng tập tune. Với OLS, điểm `Q = (RMSE + MAE + |Bias| + P90_RMSE_nhóm)/4` xấp xỉ

```text
Q = (310.599864 + 281.222050 + 30.975785 + 437.873041) / 4
  ≈ 265.167685 mg/dL
```

Sau khi chọn [cấu hình tốt nhất của từng họ](../../ml/results/run/algorithm_comparison.csv), OLS, Ridge với α = 0,001 và PLS3 đều nằm trong vùng 5% quanh điểm nhỏ nhất. Ba ứng viên có cùng dung lượng hệ số. Với [dung sai](../../ml/config/study.json) `10⁻⁸ + 10⁻¹⁰ × |Qmin|`, OLS và PLS3 hòa điểm. [decision.json](../../ml/results/run/decision.json) ghi quyết định chọn OLS. [protocol.json](../../ml/results/run/protocol.json) ghi mã băm của từng mô hình trước khi tính chỉ số test. Các hệ số giữ nguyên sau bước fit.

## 9. Bước 6 — suy luận đối chiếu qua ba thành phần PLS

Đối với `test-0001`, tính `t=(z−mean_Z_fit)R`. Ví dụ thành phần thứ nhất (các số dưới được in tròn):

```text
t1 ≈ (−0.875546615421212)×0.622810836517082
    +(−0.857908936308254)×0.632519870244136
    +(−0.837143062420414)×0.460462024125804
   ≈ −1.4734169580401424
```

Toàn bộ ba thành phần:

`t=[−1.4734169580401424, 0.023494966716756382, −0.013073635479545908]`.

Nhân với q đã học từ fit:

```text
t1 q1 = 19.586636900416828 mg/dL
t2 q2 = 57.162840314296530 mg/dL
t3 q3 = −1.026580136245728 mg/dL
```

Cộng trung bình nhãn fit:

`g_hat=416.82794314720815+19.586636900416828+57.162840314296530−1.026580136245728 = 492.55084022567576 mg/dL`.

Lưu ý chưa dùng `25 mmol/L` của mẫu test vào bất kỳ phép dự đoán nào ở trên.

## 10. Bước 7 — tính trực tiếp bằng OLS

Công thức trên đơn vị AU gốc là `ŷ = b + w850 A850 + w940 A940 + w1050 A1050`. Khi xuất mô hình, chương trình lấy `b = f(0)` rồi tính từng `wj = f(ej) − b` với `ej` là vector cơ sở tương ứng. Chương trình đối chiếu dự đoán từ các hệ số này với thư viện trên dữ liệu fit và tune.

Dưới đây là [hệ số OLS](../../ml/results/run/models/ols.json) và [từng tích cho mẫu đầu tiên](../../ml/results/run/worked_example_ols.json), làm tròn để dễ đọc.

| Bước sóng | Độ hấp thụ nguồn (AU) | Hệ số (mg/dL trên AU) | Tích (mg/dL) |
| --- | ---: | ---: | ---: |
| 850 nm | 0,019665002822876 | −519899,415865 | −10223,823481 |
| 940 nm | 0,0270817577838898 | −701897,095929 | −19008,607141 |
| 1050 nm | 0,0243116617202759 | 1262786,003778 | 30700,426149 |

Tổng ba tích xấp xỉ 1467,995527 mg/dL. Cộng hệ số chặn −975,444687 mg/dL cho **492,550840 mg/dL**. Kết quả OLS trùng với giá trị PLS ở mục 9 đến sáu chữ số thập phân.

Các hệ số đã bao gồm phép chuẩn hóa. Dùng trực tiếp ba AU theo đúng thứ tự bước sóng và chỉ chuẩn hóa một lần trong giai đoạn học mô hình.

## 11. Vì sao phép tính tạo được đơn vị nồng độ?

Trong hiệu chuẩn, mô hình được học để biến `X` thành `y` **đã có đơn vị mg/dL**. Loading đích và trọng số hồi quy do đó có thang đơn vị tương ứng; tích trọng số với đặc trưng và cộng intercept cho số mg/dL. Không phải một định luật cho rằng mọi tín hiệu quang đều xác định duy nhất glucose. Đây là hàm xấp xỉ đã học từ nồng độ chuẩn, cần được đánh giá bằng các nồng độ không tham gia học.

Các hệ số lớn, gồm dấu âm/dương, là hệ số hồi quy kết hợp các kênh rất tương quan, không phải hệ số hấp thụ mol ε của glucose. Dấu âm không chứng minh glucose hấp thụ âm. Tương quan fit giữa các kênh khoảng 0.998; mô hình dùng hiệu giữa những đại lượng gần nhau, nên thay đổi nhỏ có thể gây thay đổi lớn ở kết quả. Riêng tăng đầu vào A1050 thêm 0.0001 AU, giữ hai kênh còn lại, làm dự đoán tăng khoảng `1262786,003778 × 0,0001 ≈ 126,2786 mg/dL`. Đây là độ nhạy toán học của mô hình, không phải số nhiễu đã đo.

## 12. Bước 8 — mở tham chiếu và kiểm chứng sai số

Sau dự đoán mới dùng nhãn test:

`g_ref=25×18.0156=450.39 mg/dL`.

```text
Sai số có dấu      ≈ 492,550840 − 450,39 = +42,160840 mg/dL
Sai số tuyệt đối   ≈ 42,160840 mg/dL
Sai số tương đối   ≈ 100 × 42,160840 / 450,39 = 9,360963%
```

Mẫu này có sai số tương đối khoảng 9.36%, nhưng không đại diện cho toàn bộ test. Trên 120 dòng, MAE=227.365972 mg/dL, RMSE=275.488551 mg/dL, Bias=+90.208310 mg/dL. MARD=48.892311% trên 87 tham chiếu dương; 33 tham chiếu bằng 0 vẫn tính MAE/RMSE/Bias nhưng không có sai số tương đối.

Baseline luôn dự đoán trung bình nhãn fit. [Bảng so sánh](../../ml/results/run/test_comparison.csv) ghi RMSE của baseline là 288,386562 mg/dL, Bias là +63,433930 mg/dL và MARD là 44,777499%. RMSE của OLS thấp hơn khoảng 4,47% nhưng Bias và MARD cao hơn. [So cặp theo nhóm](../../ml/results/run/paired_baseline_ols.json) cho khoảng 95% của chênh lệch RMSE từ −33,12 đến +7,23 mg/dL. Khoảng này chứa 0 nên kết quả chưa xác lập mức giảm sai số. Xem [báo cáo toàn tập](../../ml/results/run/REPORT.vi.md) để biết các giới hạn.

## 13. Datasheet tham gia ví dụ ở đâu?

- Bước sóng LED và đáp ứng OPT101 giúp xác định ba kênh cần nghiên cứu; không tạo các giá trị AU của mẫu.
- Phổ LED rộng và đáp ứng detector cho thấy dataset máy quang phổ chưa đồng nhất đầu vào phần cứng, do đó chưa chuyển thẳng hệ số lên thiết bị.
- ADS1115 ở thang ±2,048 V cho bước mã 62,5 µV. Đây là thông số điện áp. Để quy đổi sang mg/dL cần hiệu chuẩn riêng.
- TMP117/TSL2591 mô tả điều kiện nhiệt/quang phải kiểm chứng; không được giả các phép đo cảm biến này trong dataset nguồn.
- ESP32-S3 giúp đánh giá khả năng thực hiện ba phép nhân/ba phép cộng và lưu bốn hệ số float32 16 byte; chưa đo được thời gian/năng lượng MCU từ ví dụ phần mềm.

Muốn lặp lại bằng thiết bị thật, cần đo đặc trưng quang của mẫu chuẩn trên chính ba LED/OPT101/ADS1115, ghép với nhãn glucose có căn cứ, học lại hiệu chuẩn và đánh giá độc lập. Ví dụ `ADC=16000 → 1 V` tại PGA±2.048 V chỉ là đổi mã sang điện áp, không đủ suy glucose. Không có điện áp đo hoặc mã ADC nào của `test-0001` trong nguồn hiện tại.

## 14. Tái tạo phép tính

Chạy đoạn Python sau từ thư mục `Project_CE`. Đoạn mã chỉ cần thư viện chuẩn. Nó đọc mô hình OLS và hàng `test-0001` từ CSV nguồn, kiểm tra mã băm của mô hình, tính dự đoán theo thứ tự đặc trưng rồi đối chiếu với kết quả đã lưu.

```python
import csv
import hashlib
import json
import math
from pathlib import Path

run = Path("ml/results/run")
protocol = json.loads((run / "protocol.json").read_text(encoding="utf-8"))
model_bytes = (run / "models/ols.json").read_bytes()
assert hashlib.sha256(model_bytes).hexdigest() == protocol["frozen_models"]["ols"]
model = json.loads(model_bytes)
example = json.loads((run / "worked_example_ols.json").read_text(encoding="utf-8"))

with Path("ml/data/reference/samples.csv").open(encoding="utf-8", newline="") as stream:
    sample = next(row for row in csv.DictReader(stream) if row["sample_id"] == "test-0001")

values = [float(sample[name]) for name in model["features"]]
estimate = model["intercept_mg_dl"] + sum(
    w * a for w, a in zip(model["weights"], values, strict=True)
)
assert sample["sample_id"] == example["sample_id"]
assert math.isclose(estimate, example["estimated_glucose_mg_dl"], rel_tol=0, abs_tol=1e-7)
reference = float(sample["glucose_mg_dl"])
print(f"{estimate:.6f} mg/dL, sai số {estimate - reference:+.6f} mg/dL")
```

Kết quả dự kiến là `492.550840 mg/dL, sai số +42.160840 mg/dL`. Các chữ số cuối có thể khác khi thay đổi thứ tự phép cộng.

Để xác minh cả bộ kết quả đã có, dùng `python tools/study/verify_results.py` trong [môi trường của dự án](REPRODUCIBILITY.md). [Firmware](../../firmware/README.md) hiện chỉ thu hai kênh 940 và 850 nm. Cần đủ ba đầu vào quang học và hiệu chuẩn riêng trên thiết bị trước khi đánh giá khả năng dự đoán từ phần cứng.
