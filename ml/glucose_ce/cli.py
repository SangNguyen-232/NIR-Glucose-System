"""Run comparison or apply its exact frozen model to source absorbances."""

from __future__ import annotations

import argparse
import csv
import json
import math
import os
import tempfile
from pathlib import Path

from .models import predict_export


def _validate_output(output: Path, inputs: tuple[Path, ...]):
    """Never replace inference inputs, calibrated models or an existing result."""
    resolved = output.resolve()
    for source in inputs:
        same_file = output.exists() and source.exists() and output.samefile(source)
        if resolved == source.resolve() or same_file:
            raise ValueError("Output must differ from the input CSV and model file")
    # exists() alone misses a dangling symlink. link() below also enforces this
    # condition atomically when another writer creates the destination later.
    if output.exists() or output.is_symlink():
        raise ValueError("Output already exists; refusing to overwrite it")


def _write_new_csv(output: Path, rows: list[dict]):
    """Publish a complete CSV atomically, without ever clobbering a destination."""
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w",
            encoding="utf-8",
            newline="",
            dir=output.parent,
            prefix=f".{output.name}.",
            suffix=".tmp",
            delete=False,
        ) as stream:
            temporary = Path(stream.name)
            writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
            stream.flush()
            os.fsync(stream.fileno())
        # The temporary file and destination share a filesystem. Creating a
        # hard link is atomic and fails if ANY destination entry already exists.
        os.link(temporary, output)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


def _read_inputs(path: Path, model: dict) -> list[dict]:
    """Reject ambiguous columns and truncated records before inference."""
    with path.open(newline="", encoding="utf-8-sig") as stream:
        reader = csv.DictReader(stream, strict=True)
        columns = reader.fieldnames
        if not columns:
            raise ValueError("Input CSV is empty")
        if any(not name.strip() for name in columns) or len(set(columns)) != len(columns):
            raise ValueError("CSV column names must be unique and nonempty")
        reserved = {"estimated_glucose_mg_dl", "algorithm", "algorithm_version", "result_status"}
        if conflicts := reserved.intersection(columns):
            raise ValueError(f"Input already contains result columns: {sorted(conflicts)}")
        missing = set(model["features"]).difference(columns)
        if model["algorithm"] == "ols_temperature":
            missing.discard("temperature_c")  # Missing temperatures use the frozen fit median.
        if missing:
            raise ValueError(f"Missing model features: {sorted(missing)}")
        rows = []
        for row in reader:
            if None in row or None in row.values():
                raise ValueError(f"Wrong number of fields at line {reader.line_num}")
            rows.append(row)
    if not rows:
        raise ValueError("Input CSV is empty")
    return rows


def _predict(model, rows):
    if model.get("algorithm") == "ols_temperature":
        from .temperature import predict_temperature

        predictions = predict_temperature(model, rows)
    else:
        x = [[float(row[k]) for k in model["features"]] for row in rows]
        predictions = predict_export(model, x)
    for row, value in zip(rows, predictions, strict=True):
        if not math.isfinite(value):
            raise ValueError("Nonfinite model prediction")
        row.update(
            estimated_glucose_mg_dl=float(value),
            algorithm=model["algorithm"],
            algorithm_version=model["algorithm_version"],
            result_status="reference_only_unverified_hardware_transfer",
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    run = commands.add_parser(
        "run", help="Run the complete self-contained study without invoking pytest"
    )
    run.add_argument("--root", type=Path, default=Path.cwd())
    run.add_argument("--out", type=Path, default=Path("ml/results/run"))
    infer = commands.add_parser(
        "predict",
        help="Apply frozen mathematical model; inputs must be matching reference absorbances",
    )
    infer.add_argument("--model", type=Path, required=True)
    infer.add_argument("--input", type=Path, required=True)
    infer.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    if args.command == "run":
        from .study import run_study as execute

        destination = args.out if args.out.is_absolute() else args.root / args.out
        result = execute(args.root.resolve(), destination.resolve())
        print(json.dumps(result, ensure_ascii=False, indent=2))
    else:
        try:
            _validate_output(args.out, (args.input, args.model))
            model = json.loads(args.model.read_text(encoding="utf-8"))
            if not isinstance(model, dict) or not isinstance(model.get("features"), list):
                raise ValueError("Expected a model object with a feature list")
            rows = _read_inputs(args.input, model)
            _predict(model, rows)
            _write_new_csv(args.out, rows)
        except FileExistsError:
            parser.error("Output already exists; refusing to overwrite it")
        except (ValueError, csv.Error, KeyError, TypeError, OSError) as error:
            parser.error(str(error))
        print(f"Wrote {len(rows)} reference-only estimates to {args.out}")


if __name__ == "__main__":
    main()
