#!/usr/bin/env python3
"""Publish a single study only after its tests and independent checks succeed."""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

# Set these before importing NumPy or scikit-learn in this process.
os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
os.environ["OPENBLAS_NUM_THREADS"] = "1"
os.environ["OMP_NUM_THREADS"] = "1"
sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "ml"))

from glucose_ce.io import sha256, write_json  # noqa: E402
from glucose_ce.study import run_study  # noqa: E402
from verify_results import verify  # noqa: E402


def _check_destination(out: Path) -> None:
    for directory in (out.parent.parent, out.parent, out):
        if directory.is_symlink() or directory.resolve() != directory:
            raise ValueError(f"Refusing a redirected results directory: {directory}")
        if directory.exists() and not directory.is_dir():
            raise ValueError(f"Expected a directory: {directory}")
    if not out.exists() or not any(out.iterdir()):
        return
    manifest = out / "manifest.json"
    if not manifest.is_file():
        raise ValueError("Refusing to replace a directory without a study manifest")
    recorded = json.loads(manifest.read_text(encoding="utf-8"))
    allowed = set(recorded["artifact_sha256"]) | {"manifest.json", "verification.json"}
    for path in out.rglob("*"):
        if path.is_symlink() or path.resolve() != path:
            raise ValueError(f"Refusing a redirected result: {path}")
        if path.is_file() and path.relative_to(out).as_posix() not in allowed:
            raise ValueError(f"Unlisted file in results directory: {path}")


def _test_and_verify(root: Path, out: Path) -> dict:
    env = {**os.environ, "PYTHONPATH": str(root / "ml"), "GLUCOSE_CE_RESULTS": str(out)}
    # The integration tests read the same study. No second calibration run.
    with tempfile.TemporaryDirectory(prefix="ce-single-test-") as temporary:
        subprocess.run(
            [
                sys.executable,
                "-B",
                "-m",
                "pytest",
                "-q",
                "-p",
                "no:cacheprovider",
                "--basetemp",
                temporary,
                "--junitxml",
                str(out / "pytest.xml"),
            ],
            cwd=root,
            env=env,
            check=True,
        )
    manifest = json.loads((out / "manifest.json").read_text(encoding="utf-8"))
    manifest["execution"] = {
        "study_runs": 1,
        "pytest_invocations": 1,
        "pytest_exit_code": 0,
        "status": "tests_passed",
    }
    manifest["artifact_sha256"]["pytest.xml"] = sha256(out / "pytest.xml")
    write_json(out / "manifest.json", manifest)
    verification = verify(root, out)
    write_json(out / "verification.json", verification)
    return {**manifest["execution"], "pytest": verification["pytest"]}


def _publish(staged: Path, out: Path) -> None:
    previous = staged.parent / "previous"
    if out.exists():
        out.rename(previous)
    try:
        staged.rename(out)
    except BaseException:
        if previous.exists():
            previous.rename(out)
        raise
    if previous.exists():
        shutil.rmtree(previous)


def run_once(root: Path) -> dict:
    if not __debug__:
        raise RuntimeError("Verification requires Python without -O or -OO")
    root = root.resolve()
    out = root / "ml/results/run"
    _check_destination(out)
    out.parent.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix=".study-", dir=out.parent))
    staged = work / "run"
    try:
        summary = run_study(root, staged)
        execution = _test_and_verify(root, staged)
        _check_destination(out)
        _publish(staged, out)
    finally:
        # Never erase the backup if rollback itself fails.
        if not (work / "previous").exists():
            shutil.rmtree(work)
    return {**summary, "output": str(out), "execution": execution, "verification_passed": True}


if __name__ == "__main__":
    print(json.dumps(run_once(ROOT), ensure_ascii=False, indent=2))
