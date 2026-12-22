"""Validate measured reference inputs and separate compositions before any fit."""

from __future__ import annotations

import csv
from itertools import combinations
from pathlib import Path

import numpy as np
from sklearn.model_selection import GroupShuffleSplit

FEATURES = ["a850", "a940", "a1050"]
SPLIT_NAMES = ("fit", "tune", "test")


def load_samples(path):
    with Path(path).open(newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream)
        header = reader.fieldnames or []
        if len(header) != len(set(header)):
            raise ValueError("Duplicate reference CSV columns")
        rows = list(reader)
    if not rows:
        raise ValueError("Empty reference dataset")
    required = set(
        FEATURES + ["sample_id", "group_id", "source_partition", "glucose_mmol_l", "glucose_mg_dl"]
    )
    missing = required.difference(header)
    if missing:
        raise ValueError(f"Missing columns: {sorted(missing)}")
    seen = set()
    for line, row in enumerate(rows, start=2):
        if None in row or None in row.values():
            raise ValueError(f"Unexpected reference CSV column count at row {line}")
        if not row["sample_id"].strip() or not row["group_id"].strip():
            raise ValueError(f"Missing sample or composition ID at row {line}")
        if row["sample_id"] in seen:
            raise ValueError(f"Duplicate sample ID at row {line}")
        seen.add(row["sample_id"])
        values = [float(row[k]) for k in FEATURES + ["glucose_mmol_l", "glucose_mg_dl"]]
        if not np.isfinite(values).all() or values[-2] < 0 or values[-1] < 0:
            raise ValueError(f"Invalid numerical model input/reference: {row['sample_id']}")
        if not np.isclose(values[-1], values[-2] * 18.0156, rtol=1e-10, atol=1e-8):
            raise ValueError("Reference unit conversion mismatch")
    return rows


def arrays(rows):
    return (
        np.asarray([[float(r[k]) for k in FEATURES] for r in rows]),
        np.asarray([float(r["glucose_mg_dl"]) for r in rows]),
        np.asarray([r["group_id"] for r in rows]),
    )


def validate_splits(splits):
    """Ensure each sample appears once and no composition crosses a split boundary."""
    if set(splits) != set(SPLIT_NAMES) or not all(splits.values()):
        raise ValueError("Expected nonempty fit, tune and test splits")
    samples = {k: {row["sample_id"] for row in batch} for k, batch in splits.items()}
    groups = {k: {row["group_id"] for row in batch} for k, batch in splits.items()}
    for key, ids in samples.items():
        if len(ids) != len(splits[key]):
            raise ValueError(f"Duplicate sample within {key}")
    for a, b in combinations(SPLIT_NAMES, 2):
        if samples[a] & samples[b]:
            raise ValueError(f"Found sample overlap across {a}/{b}")
        if groups[a] & groups[b]:
            raise ValueError(f"Found composition overlap across {a}/{b}")
    return set.union(*samples.values())


def partition(rows, config):
    calibration = [r for r in rows if r["source_partition"] == "calibration"]
    test = [r for r in rows if r["source_partition"] == "test"]
    if len(calibration) + len(test) != len(rows) or not calibration or not test:
        raise ValueError("Only calibration and independent test partitions are supported")
    x, y, groups = arrays(calibration)
    splitter = GroupShuffleSplit(
        n_splits=1, test_size=config["tune_group_fraction"], random_state=config["seed"]
    )
    fit_idx, tune_idx = next(splitter.split(x, y, groups))
    result = {
        "fit": [calibration[i] for i in fit_idx],
        "tune": [calibration[i] for i in tune_idx],
        "test": test,
    }
    validate_splits(result)
    return result
