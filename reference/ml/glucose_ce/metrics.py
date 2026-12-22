"""Error and conditional uncertainty definitions shared by every candidate."""

from __future__ import annotations

from collections.abc import Iterator

import numpy as np


def errors(reference, prediction) -> dict:
    y, p = np.asarray(reference, dtype=float), np.asarray(prediction, dtype=float)
    if y.ndim != 1 or p.shape != y.shape or not len(y):
        raise ValueError("Reference and prediction must be nonempty, equally sized vectors")
    if not np.isfinite(y).all() or not np.isfinite(p).all() or (y < 0).any():
        raise ValueError("Finite vectors and nonnegative reference concentrations required")
    e = p - y
    positive = y > 0
    return {
        "n": len(y),
        "mae_mg_dl": float(np.mean(np.abs(e))),
        "rmse_mg_dl": float(np.sqrt(np.mean(e**2))),
        "bias_mg_dl": float(np.mean(e)),
        "mard_percent": float(100 * np.mean(np.abs(e[positive]) / y[positive]))
        if positive.any()
        else None,
        "mard_n": int(positive.sum()),
        "mard_excluded_zero_reference_n": int((~positive).sum()),
        "negative_prediction_n": int((p < 0).sum()),
    }


def _group_indices(groups, sample_count):
    # Preserve labels until validated: np.asarray(["mix", np.nan]) converts NaN to "nan".
    labels = np.asarray(groups, dtype=object)
    if labels.shape != (sample_count,):
        raise ValueError("Group labels must be one-dimensional and align with all samples")
    for value in labels:
        if isinstance(value, str):
            if not value.strip():
                raise ValueError("Missing composition group label")
        elif not isinstance(value, (int, float, np.number)) or not np.isfinite(value):
            raise ValueError("Expected a finite number or nonempty string as group label")
    try:
        unique = np.unique(labels)
    except TypeError as exc:
        raise ValueError("Group labels must be comparable scalar values") from exc
    return {key: np.flatnonzero(labels == key) for key in unique}


def bootstrap_indices(
    groups, sample_count, *, seed, repetitions
) -> tuple[int, Iterator[np.ndarray]]:
    """Draw whole groups with replacement in a stable order for both bootstrap methods."""
    indices = list(_group_indices(groups, sample_count).values())
    count = len(indices)
    if count < 2:
        raise ValueError("At least two composition groups are required")
    if not isinstance(repetitions, (int, np.integer)) or repetitions < 2:
        raise ValueError("At least two integer bootstrap repetitions are required")
    rng = np.random.default_rng(seed)
    draws = (
        np.concatenate([indices[i] for i in rng.integers(count, size=count)])
        for _ in range(repetitions)
    )
    return count, draws


def group_errors(reference, prediction, groups) -> list[dict]:
    y, p = np.asarray(reference), np.asarray(prediction)
    errors(y, p)
    indices = _group_indices(groups, len(y))
    return [{"group_id": str(k), **errors(y[i], p[i])} for k, i in indices.items()]


def selection_score(reference, prediction, groups) -> dict:
    result = errors(reference, prediction)
    rows = group_errors(reference, prediction, groups)
    p90 = float(np.percentile([r["rmse_mg_dl"] for r in rows], 90))
    result["group_rmse_p90_mg_dl"] = p90
    result["score_mg_dl"] = (
        result["rmse_mg_dl"] + result["mae_mg_dl"] + abs(result["bias_mg_dl"]) + p90
    ) / 4
    return result


def cluster_bootstrap(reference, prediction, groups, *, seed: int, repetitions: int) -> dict:
    """Resample whole composition groups, conditional on this frozen model and test day."""
    y, p = np.asarray(reference), np.asarray(prediction)
    errors(y, p)
    count, samples = bootstrap_indices(groups, len(y), seed=seed, repetitions=repetitions)
    names = ["mae_mg_dl", "rmse_mg_dl", "bias_mg_dl", "mard_percent"]
    draws = {k: [] for k in names}
    for selected in samples:
        row = errors(y[selected], p[selected])
        for k in names:
            if row[k] is not None:
                draws[k].append(row[k])
    return {
        "method": "percentile composition-cluster bootstrap",
        "seed": int(seed),
        "repetitions": int(repetitions),
        "groups": count,
        "coverage": 0.95,
        "scope": "Conditional on fixed model, observed composition mix and single test day; not hardware or clinical uncertainty",
        "intervals": {
            k: {
                "low": float(np.percentile(v, 2.5)),
                "high": float(np.percentile(v, 97.5)),
                "valid_draws": len(v),
            }
            if v
            else None
            for k, v in draws.items()
        },
    }
