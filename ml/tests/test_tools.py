"""Check publication and verification without running a second study."""

from pathlib import Path

import pytest

import run_once as runner
import verify_results as verifier
from glucose_ce.io import write_json
from glucose_ce.manifest import artifact_hashes, input_hashes, source_hashes

ROOT = Path(__file__).resolve().parents[2]


@pytest.fixture
def existing_run(tmp_path):
    out = tmp_path / "ml/results/run"
    out.mkdir(parents=True)
    (out / "old.csv").write_bytes(b"previous result")
    write_json(out / "manifest.json", {"artifact_sha256": artifact_hashes(out)})
    return out


@pytest.mark.parametrize("stage", ["calibration", "verification", "publication"])
def test_failed_run_preserves_previous_results(tmp_path, monkeypatch, existing_run, stage):
    def simulate_study(root, out):
        out.mkdir()
        (out / "new.csv").write_bytes(b"new result")
        if stage == "calibration":
            raise ValueError("calibration")
        return {}

    def simulate_checks(root, out):
        if stage == "verification":
            raise ValueError("verification")
        return {}

    rename = Path.rename

    def simulate_publication(path, target):
        if path.name == "run" and path.parent.name.startswith(".study-"):
            raise OSError("publication")
        return rename(path, target)

    monkeypatch.setattr(runner, "run_study", simulate_study)
    monkeypatch.setattr(runner, "_test_and_verify", simulate_checks)
    monkeypatch.setattr(Path, "rename", simulate_publication)
    with pytest.raises((ValueError, OSError), match=stage):
        runner.run_once(tmp_path)
    assert (existing_run / "old.csv").read_bytes() == b"previous result"
    assert not (existing_run / "new.csv").exists()
    assert list(existing_run.parent.iterdir()) == [existing_run]


def test_runner_protects_unlisted_files(existing_run, tmp_path):
    notes = existing_run / "notes.txt"
    notes.write_bytes(b"local notes")
    with pytest.raises(ValueError, match="Unlisted file"):
        runner.run_once(tmp_path)
    assert notes.read_bytes() == b"local notes"


def test_verifier_checks_complete_source_inventory_and_artifact_bytes(tmp_path):
    report = tmp_path / "report.txt"
    report.write_bytes(b"saved output")
    manifest = {
        "protocol_kind": "single_run_study",
        "verification_receipt": "verification.json",
        "execution": {"study_runs": 1, "pytest_invocations": 0, "status": "study_complete"},
        "input_sha256": input_hashes(ROOT),
        "code_sha256": source_hashes(ROOT),
        "artifact_sha256": artifact_hashes(tmp_path),
    }
    write_json(tmp_path / "manifest.json", manifest)
    verifier._verify_inventory(ROOT, tmp_path)
    report.write_bytes(b"edited output")
    with pytest.raises(AssertionError, match="Changed file: report.txt"):
        verifier._verify_inventory(ROOT, tmp_path)
    del manifest["code_sha256"]["tools/study/run_once.py"]
    write_json(tmp_path / "manifest.json", manifest)
    with pytest.raises(AssertionError, match="code_sha256"):
        verifier._verify_inventory(ROOT, tmp_path)


def test_swapped_assignments_are_rejected(tmp_path):
    (tmp_path / "split_assignments.csv").write_bytes(b"sample_id,group_id,split\nrow,g,test\n")
    splits = {"fit": [{"sample_id": "row", "group_id": "g"}]}
    with pytest.raises(AssertionError, match="split assignments"):
        verifier._verify_splits(tmp_path, splits)
