# Offline Reference Analysis on DataverseNO Spectra

This directory contains a standalone Python study independent of firmware compilation. The [S. S. Fuglerud dataset](https://doi.org/10.18710/NSHFAK) (DataverseNO v2.1, CC0-1.0) contains 393 NIR spectra of aqueous glucose solutions mixed with interferents in PBS buffer. The [author's README](ml/data/reference/source_readme.txt) documents the spectrometer, acquisition conditions, and variables.

Model inputs are absorbance values (AU) exported by the source benchtop spectrometer, and targets are prepared reference glucose concentrations (converted from mmol/L to mg/dL). **Do not apply these coefficients to ADC counts or voltages from the NIR hardware PCB.** Results evaluate only the external reference dataset and do not validate the measurement accuracy of the PCB.

## Reproducing the Study

### Docker

From the **repository root**, one level above this directory, run the following commands in Ubuntu Bash. Creating the results directory first and using your guest user ID keeps the generated files writable by your account.

```sh
mkdir -p build/docker-study
docker compose run --rm --build --user "$(id -u):$(id -g)" study
docker compose run --rm --user "$(id -u):$(id -g)" study python tools/study/verify_results.py
```

The image installs the Python dependencies at build time. The study and verifier run offline. A successful run publishes `REPORT.md`, `manifest.json`, `verification.json`, plots and models in `build/docker-study/run/`. See [the Docker guide](../GUIDE.md#63-containerized-build-with-docker) for PowerShell commands and rerun behavior.

### Native Python

From `NIR-Glucose-System/reference/`, use a dedicated **Python 3.11** virtual environment (see [GUIDE.md](../GUIDE.md#7-setting-up-and-running-the-offline-reference-ml-study) for step-by-step OS-specific setup). Install the pinned dependencies in [pyproject.toml](pyproject.toml) once, then run and verify the study offline:

```sh
python -m pip install -e ".[lint]"
python tools/study/run_once.py
python tools/study/verify_results.py
python -m ruff check ml/glucose_ce tools/study
python -m ruff format --check ml/glucose_ce tools/study
```

[run_once.py](tools/study/run_once.py) stages results in a temporary directory and runs [verify_results.py](tools/study/verify_results.py) before atomically publishing to `ml/results/run/`. Inspect `REPORT.md` for test-set errors and plots, `manifest.json` for SHA-256 provenance of code, inputs, and artifacts, and `verification.json` for the independent verification receipt. Generated result files are local-only and excluded from Git.

The [three-wavelength extract](ml/data/reference/samples.csv), [full-spectrum archive](ml/data/reference/full_spectra.npz), and [pinned source metadata](ml/data/reference/metadata.json) are bundled in the repository. To re-download and verify the raw DataverseNO files independently before running the study, run:

```sh
python tools/study/fetch_reference.py --output local/extraction
```

This writes a separate verified extract into `local/extraction/` without modifying bundled files.

## Interpreting Results

- [study.json](ml/config/study.json) compares `OLS`, `Ridge`, `PLS`, and `SVR-RBF` at 850, 940, and 1050 nm. Identical five-analyte compositions never cross split boundaries: models are fitted on 197 fit rows, tuned on 76 tune rows, and evaluated on 120 test rows.
- The fixed baseline is the mean glucose concentration of the fit partition. Paired cluster bootstrap resamples whole composition groups with replacement on the test partition. Because all test spectra come from a single acquisition day and historical test outputs were inspected before revising the tie-breaking rule, this evaluation is retrospective.
- Source temperature (`ols_temperature`) and full-spectrum `PLS` across all 4,200 wavelengths (`pls_full_spectrum`) are evaluated separately as exploratory diagnostics outside three-wavelength model selection.
