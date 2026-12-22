"""Figures and retrospective metrics for a single external dataset."""

from __future__ import annotations

import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np


def figures(out, y, predictions, baseline, paired, spectrum):
    """Plot observed estimates and paired intervals from this run."""
    out = Path(out)
    plt.rcParams.update({"font.size": 10, "axes.spines.top": False, "axes.spines.right": False})
    all_pairs = {**paired, spectrum["algorithm"]: spectrum["paired_baseline"]}
    fig, ax = plt.subplots(figsize=(9, 4), layout="constrained")
    for i, result in enumerate(all_pairs.values()):
        interval = result["intervals"]["rmse_mg_dl"]
        ax.hlines(i, interval["low"], interval["high"], color="C0")
        ax.plot(result["observed_difference"]["rmse_mg_dl"], i, "o", color="C0")
    ax.axvline(0, color="black", linestyle="--")
    ax.set(
        yticks=range(len(all_pairs)),
        yticklabels=list(all_pairs),
        xlabel="RMSE mô hình − RMSE mốc so sánh (mg/dL)",
        title="Chênh lệch RMSE trên phổ DataverseNO và khoảng bootstrap theo nhóm",
    )
    fig.savefig(out / "paired_baseline.png", dpi=180)
    plt.close(fig)

    with (out / "full_spectrum/glucose_estimates.csv").open(newline="", encoding="utf-8") as stream:
        full_rows = list(csv.DictReader(stream))
    full_prediction = np.asarray([float(r["estimated_glucose_mg_dl"]) for r in full_rows])
    all_predictions = {**predictions, spectrum["algorithm"]: full_prediction}
    low = min(0, float(y.min()), float(min(p.min() for p in all_predictions.values())))
    high = max(float(y.max()), float(max(p.max() for p in all_predictions.values())))
    columns = min(3, len(all_predictions))
    rows = (len(all_predictions) + columns - 1) // columns
    fig, axes = plt.subplots(
        rows, columns, figsize=(4 * columns, 4 * rows), layout="constrained", squeeze=False
    )
    for ax, (name, prediction) in zip(axes.flat, all_predictions.items()):
        ax.scatter(y, prediction, s=12, alpha=0.7, label="Ước lượng")
        ax.plot([low, high], [low, high], "k--", label="Trùng với nhãn")
        ax.axhline(baseline[0], color="gray", linestyle=":", label="Trung bình tập fit")
        ax.set(xlabel="Nhãn (mg/dL)", ylabel="Ước lượng (mg/dL)", title=name)
    for ax in list(axes.flat)[len(all_predictions) :]:
        ax.remove()
    axes.flat[0].legend(fontsize=7)
    fig.suptitle("Ước lượng trên tập test của DataverseNO")
    fig.savefig(out / "all_test_predictions.png", dpi=180)
    plt.close(fig)


def _metric_row(name, metric):
    mard = metric["mard_percent"]
    relative = "—" if mard is None else f"{mard:.4f}"
    return (
        f"| {name} | {metric['mae_mg_dl']:.4f} | {metric['rmse_mg_dl']:.4f} | "
        f"{metric['bias_mg_dl']:.4f} | {relative} | {metric['negative_prediction_n']} |"
    )


def _difference(result, key):
    delta = result["observed_difference"][key]
    bounds = result["intervals"][key]
    return f"{delta:.4f} [{bounds['low']:.4f}, {bounds['high']:.4f}]"


def write_report(
    out, decision, rows, paired, spectrum, missing, median, metadata, splits, baseline_value
):
    """Use the fitted models, paired scores and source metadata from this execution."""
    selected = decision["canonical_implementation"]
    selected_pair = paired[selected]
    ci = selected_pair["intervals"]["rmse_mg_dl"]
    if ci["high"] < 0:
        interpretation = "Khoảng chênh lệch RMSE nằm dưới 0, nghiêng về mô hình."
    elif ci["low"] > 0:
        interpretation = "Khoảng chênh lệch RMSE nằm trên 0, nghiêng về mốc so sánh."
    else:
        interpretation = "Khoảng chênh lệch RMSE chứa 0, chưa đủ căn cứ kết luận sai số giảm."
    metrics = [_metric_row(r["algorithm"], r) for r in rows]
    metrics.append(_metric_row(spectrum["algorithm"], spectrum["metrics"]))
    pairs = {**paired, spectrum["algorithm"]: spectrum["paired_baseline"]}
    differences = [
        f"| {name} | {result['repetitions']} | {result['coverage']:.0%} | "
        f"{_difference(result, 'mae_mg_dl')} | {_difference(result, 'rmse_mg_dl')} |"
        for name, result in pairs.items()
    ]
    metric = selected_pair["model_metrics"]
    doi = metadata["dataset_doi"]
    text = f"""# So sánh mô hình trên phổ dung dịch của DataverseNO

[Nguồn của S. S. Fuglerud, phiên bản {metadata["dataset_version"]}](https://doi.org/{doi}) · {metadata["license"]}. Ba đầu vào là độ hấp thụ (AU) tại 850, 940 và 1050 nm của máy quang phổ nguồn. Nhãn nồng độ dung dịch được đổi từ mmol/L sang mg/dL với hệ số {metadata["mg_dl_per_mmol_l"]}.

Tập fit có {len(splits["fit"])} dòng và tập tune có {len(splits["tune"])} dòng. Tập test có {metric["n"]} dòng thuộc {selected_pair["n_groups"]} nhóm thành phần trong một ngày. Các nhóm được tách trước khi học hệ số. Quy tắc chọn trên tập tune giữ **{selected}** trong lần chạy này. Kết quả test từng được xem trước khi sửa quy tắc xử lý hòa điểm, nên đây là đánh giá hồi cứu.

## Sai số trên tập test

MAE, RMSE và độ lệch trung bình tính theo mg/dL. Sai số có dấu bằng ước lượng trừ nhãn. MARD dùng {metric["mard_n"]} nhãn dương và loại {metric["mard_excluded_zero_reference_n"]} nhãn bằng 0 khỏi riêng phép tính này.

| Phương pháp | MAE | RMSE | Độ lệch | MARD (%) | Số ước lượng âm |
| --- | ---: | ---: | ---: | ---: | ---: |
{chr(10).join(metrics)}

Hai phép thử thăm dò được tách khỏi lựa chọn giữa OLS, Ridge, PLS và SVR-RBF. OLS có thêm nhiệt độ dùng trung vị tập fit ({median:.4f} °C) cho các dòng thiếu nhiệt độ nguồn ({missing["fit"]} fit, {missing["tune"]} tune, {missing["test"]} test). PLS toàn phổ dùng {spectrum["channels"]} bước sóng và {spectrum["n_components"]} thành phần.

## Chênh lệch so với trung bình tập fit

Mốc cố định là {baseline_value:.4f} mg/dL. Mỗi lượt bootstrap lấy lại nguyên nhóm thành phần có hoàn lại và dùng cùng các dòng cho cả hai phía. Δ là sai số của mô hình trừ sai số của mốc. Khoảng trong ngoặc vuông dùng phân vị bootstrap, đơn vị mg/dL.

| Phương pháp | Lượt | Mức | ΔMAE [cận dưới, cận trên] | ΔRMSE [cận dưới, cận trên] |
| --- | ---: | ---: | --- | --- |
{chr(10).join(differences)}

**{selected}** có ΔRMSE = {selected_pair["observed_difference"]["rmse_mg_dl"]:.4f} mg/dL. {interpretation} Các khoảng chỉ phản ánh việc lấy lại nhóm trên dữ liệu đã quan sát với hệ số cố định. Chưa có đánh giá giữa nhiều ngày test hoặc trên thiết bị khác.

![Chênh lệch sai số](paired_baseline.png)

![Ước lượng và nhãn](all_test_predictions.png)
"""
    (Path(out) / "REPORT.vi.md").write_text(text, encoding="utf-8", newline="\n")
