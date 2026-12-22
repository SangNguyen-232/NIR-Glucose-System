"""Four complete concentration estimators and portable mathematical exports."""

from __future__ import annotations

from itertools import product

import numpy as np
from sklearn.cross_decomposition import PLSRegression
from sklearn.linear_model import LinearRegression, Ridge
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler
from sklearn.svm import SVR


def candidates(config):
    for name in ("ols", "ridge", "pls"):
        for params in config["grids"][name]:
            yield name, params
    grid = config["grids"]["svr_rbf"]
    for c, eps, gamma in product(grid["C"], grid["epsilon"], grid["gamma"]):
        yield "svr_rbf", {"C": c, "epsilon": eps, "gamma": gamma}


def fit_model(name, params, x, y):
    estimators = {
        "ols": LinearRegression,
        "ridge": lambda **p: Ridge(solver="svd", **p),
        "pls": lambda **p: PLSRegression(scale=False, **p),
        "svr_rbf": SVR,
    }
    if name not in estimators:
        raise ValueError(f"Unknown algorithm: {name}")
    model = make_pipeline(StandardScaler(), estimators[name](**params))
    model.fit(np.asarray(x), np.asarray(y))
    return model


def predict_model(model, x):
    return np.asarray(model.predict(x), dtype=float).reshape(-1)


def export_model(model, name, params, features, version):
    artifact = {
        "schema_version": 1,
        "algorithm": name,
        "algorithm_version": version,
        "features": list(features),
        "input_unit": "source instrument absorbance (log base unspecified)",
        "output_unit": "mg/dL",
        "parameters": dict(params),
        "applicability": "External reference instrument only; calibration transfer to Proposal hardware unverified",
    }
    if name != "svr_rbf":
        # Entire composition of scalers/PLS centering is affine: probe basis,
        # then verify against sklearn over the observed domain in the runner.
        b = float(predict_model(model, np.zeros((1, len(features))))[0])
        w = predict_model(model, np.eye(len(features))) - b
        artifact.update(kind="affine", intercept_mg_dl=b, weights=w.tolist())
    else:
        scaler, svr = model.steps[0][1], model.steps[-1][1]
        artifact.update(
            kind="rbf_svr",
            mean=scaler.mean_.tolist(),
            scale=scaler.scale_.tolist(),
            support_vectors=svr.support_vectors_.tolist(),
            dual_weights=svr.dual_coef_[0].tolist(),
            gamma=float(svr._gamma),
            intercept_mg_dl=float(svr.intercept_[0]),
        )
    return artifact


def payload_bytes(artifact):
    """Mathematical float32 parameters only; NOT full firmware RAM/Flash."""
    if artifact["kind"] == "affine":
        return 4 * (len(artifact["weights"]) + 1)
    n, p = len(artifact["dual_weights"]), len(artifact["features"])
    return 4 * (n * (p + 1) + 2 * p + 2)


def _input_matrix(artifact, x, dtype):
    x = np.asarray(x, dtype=dtype)
    p = len(artifact["features"])
    if x.ndim != 2 or x.shape[1] != p or not np.isfinite(x).all():
        raise ValueError(f"Expected finite (n,{p}) source absorbances in declared feature order")
    if artifact.get("kind") not in ("affine", "rbf_svr"):
        raise ValueError("Unsupported portable model kind")
    return x


def _parameter(artifact, key, dtype, shape=None):
    """Reject invalid model parameters before NumPy can silently broadcast them."""
    try:
        value = np.asarray(artifact[key], dtype=dtype)
    except (KeyError, TypeError, ValueError, OverflowError) as exc:
        raise ValueError(f"Invalid model parameter: {key}") from exc
    if (shape is not None and value.shape != shape) or not np.isfinite(value).all():
        raise ValueError(f"Invalid model parameter: {key}")
    return value


def _rbf_inputs(artifact, x):
    p = x.shape[1]
    mean = _parameter(artifact, "mean", x.dtype, (p,))
    scale = _parameter(artifact, "scale", x.dtype, (p,))
    gamma = _parameter(artifact, "gamma", x.dtype, ())[()]
    dual = _parameter(artifact, "dual_weights", x.dtype)
    support = _parameter(artifact, "support_vectors", x.dtype)
    if (scale <= 0).any() or gamma < 0:
        raise ValueError("RBF scales must be positive and gamma nonnegative")
    # JSON encodes an SVR with no support vectors as [] and loses the column count.
    if support.shape == (0,):
        support = support.reshape(0, p)
    if dual.ndim != 1 or support.shape != (dual.size, p):
        raise ValueError("Expected one dual weight per full-length support vector")
    return (x - mean) / scale, support, dual, gamma, scale


def predict_export(artifact, x, *, dtype=np.float64):
    x = _input_matrix(artifact, x, dtype)
    intercept = _parameter(artifact, "intercept_mg_dl", x.dtype, ())[()]
    if artifact["kind"] == "affine":
        weights = _parameter(artifact, "weights", x.dtype, (x.shape[1],))
        prediction = x @ weights + intercept
    else:
        z, support, dual, gamma, _ = _rbf_inputs(artifact, x)
        # One row at a time avoids allocating a sample × support × feature tensor.
        prediction = np.empty(len(x), dtype=x.dtype)
        for index, row in enumerate(z):
            distances = np.sum((support - row) ** 2, axis=1)
            prediction[index] = np.exp(-gamma * distances) @ dual + intercept
    if not np.isfinite(prediction).all():
        raise ValueError("Nonfinite portable model prediction")
    return prediction


def jacobian(artifact, x):
    x = _input_matrix(artifact, x, float)
    if artifact["kind"] == "affine":
        weights = _parameter(artifact, "weights", x.dtype, (x.shape[1],))
        return np.tile(weights, (len(x), 1))
    z, support, dual, gamma, scale = _rbf_inputs(artifact, x)
    gradient = np.empty_like(x)
    for index, row in enumerate(z):
        offsets = row - support
        kernel = np.exp(-gamma * np.sum(offsets**2, axis=1))
        gradient[index] = np.sum((-2 * gamma * offsets / scale) * (dual * kernel)[:, None], axis=0)
    return gradient
