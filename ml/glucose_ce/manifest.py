"""Portable file inventory shared by the study, test runner and verifier."""

from pathlib import Path

from .io import sha256

SOURCE_DIRS = ("ml/glucose_ce", "ml/tests", "tools/study")
INPUTS = (
    "ml/config/study.json",
    "ml/data/reference/full_spectra.npz",
    "ml/data/reference/full_spectra_metadata.json",
    "ml/data/reference/metadata.json",
    "ml/data/reference/repository_metadata.json",
    "ml/data/reference/samples.csv",
    "ml/data/reference/source_readme.txt",
    "pyproject.toml",
)


def input_hashes(root: Path) -> dict[str, str]:
    return {name: sha256(root / name) for name in INPUTS}


def source_hashes(root: Path) -> dict[str, str]:
    return {
        path.relative_to(root).as_posix(): sha256(path)
        for directory in SOURCE_DIRS
        for path in sorted((root / directory).rglob("*.py"))
    }


def artifact_hashes(out: Path) -> dict[str, str]:
    return {
        path.relative_to(out).as_posix(): sha256(path)
        for path in sorted(out.rglob("*"))
        if path.is_file()
        and path.relative_to(out).as_posix() not in {"manifest.json", "verification.json"}
    }
