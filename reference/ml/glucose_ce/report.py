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
        xlabel="Model RMSE − Baseline RMSE (mg/dL)",
        title="RMSE Difference on DataverseNO Spectra with Group Bootstrap Intervals",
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
        ax.scatter(y, prediction, s=12, alpha=0.7, label="Estimate")
        ax.plot([low, high], [low, high], "k--", label="Identity (y = x)")
        ax.axhline(baseline[0], color="gray", linestyle=":", label="Fit-partition mean")
        ax.set(xlabel="Reference (mg/dL)", ylabel="Estimate (mg/dL)", title=name)
    for ax in list(axes.flat)[len(all_predictions) :]:
        ax.remove()
    axes.flat[0].legend(fontsize=7)
    fig.suptitle("Predictions on the DataverseNO Test Partition")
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
        interpretation = "The RMSE difference interval lies below 0, favoring the model."
    elif ci["low"] > 0:
        interpretation = "The RMSE difference interval lies above 0, favoring the baseline."
    else:
        interpretation = (
            "The RMSE difference interval includes 0; "
            "there is insufficient evidence of an error reduction."
        )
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
    text = f"""# Model Comparison on DataverseNO Aqueous Spectra

[Source by S. S. Fuglerud, version {metadata["dataset_version"]}](https://doi.org/{doi}) · {metadata["license"]}. The three inputs are absorbances (AU) at 850, 940, and 1050 nm from the source spectrometer. Prepared solution glucose labels are converted from mmol/L to mg/dL using a factor of {metadata["mg_dl_per_mmol_l"]}.

The fit partition contains {len(splits["fit"])} rows and the tune partition contains {len(splits["tune"])} rows. The test partition contains {metric["n"]} rows across {selected_pair["n_groups"]} composition groups acquired on a single day. Composition groups were separated before fitting coefficients. The tuning selection rule retained **{selected}** in this run. Historical test results were inspected before revising the tie-breaking rule, so this is a retrospective evaluation.

## Test-Set Errors

MAE, RMSE, and mean bias are reported in mg/dL. Signed error is defined as estimate minus reference. MARD uses the {metric["mard_n"]} positive reference labels and excludes {metric["mard_excluded_zero_reference_n"]} zero-reference labels from that metric only.

| Method | MAE | RMSE | Bias | MARD (%) | Negative Estimates |
| --- | ---: | ---: | ---: | ---: | ---: |
{chr(10).join(metrics)}

Two exploratory analyses are kept separate from the selection among OLS, Ridge, PLS, and SVR-RBF. OLS with source temperature uses the fit-partition median ({median:.4f} °C) for rows missing source temperature ({missing["fit"]} fit, {missing["tune"]} tune, {missing["test"]} test). Full-spectrum PLS uses all {spectrum["channels"]} wavelengths and {spectrum["n_components"]} components.

## Difference Versus Fit-Partition Mean Baseline

The fixed baseline is {baseline_value:.4f} mg/dL. Each bootstrap draw resamples whole composition groups with replacement and evaluates both sides on the exact same rows. Δ is model error minus baseline error. Bracketed intervals are percentile bootstrap intervals in mg/dL.

| Method | Draws | Coverage | ΔMAE [low, high] | ΔRMSE [low, high] |
| --- | ---: | ---: | --- | --- |
{chr(10).join(differences)}

**{selected}** has ΔRMSE = {selected_pair["observed_difference"]["rmse_mg_dl"]:.4f} mg/dL. {interpretation} These intervals reflect only group resampling on the observed data with fixed coefficients; they do not assess multi-day test variability or transfer to other hardware.

![Paired error difference](paired_baseline.png)

![Estimates versus reference labels](all_test_predictions.png)
"""
    (Path(out) / "REPORT.md").write_text(text, encoding="utf-8", newline="\n")
