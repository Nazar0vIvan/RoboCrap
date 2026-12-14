"""Prepare a new, minimal application_state.json from one stopped installation's original copy."""

import argparse
import csv
import json
import math
import os
from pathlib import Path, PureWindowsPath
import re
import stat
import sys
import tempfile
import uuid


GAUGE = "fixture:end-gauge"
SPHERE = "fixture:sphere"


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate JSON key {key!r}")
        result[key] = value
    return result


def read(path):
    try:
        with path.open(encoding="utf-8-sig") as source:
            data = json.load(source, object_pairs_hook=unique_object)
        require(isinstance(data, dict), "expected a JSON object")
        return data
    except ValueError as error:
        raise ValueError(f"{path}: {error}") from error


def select(data, names, path):
    require(isinstance(data, dict), f"{path}: expected an object")
    try:
        return {key: data[key] for key in names.split()}
    except KeyError as error:
        raise ValueError(f"{path}.{error.args[0]}: missing required field") from error


def text(value, path):
    require(isinstance(value, str) and value.strip(), f"{path}: expected nonblank text")
    return value


def finite(value):
    return type(value) in (float, int) and abs(value) <= sys.float_info.max


def numbers(values, path, size=3):
    require(isinstance(values, list) and len(values) == size and all(map(finite, values)),
            f"{path}: expected {size} finite numbers")
    return values


def positive(value, path):
    require(finite(value) and value > 0, f"{path}: expected a positive finite number")
    return value


def integer(value, path, minimum=1):
    require(type(value) is int and minimum <= value <= 2147483647,
            f"{path}: expected an integer from {minimum} to 2147483647")
    return value


def basename(name, path):
    require(text(name, path) not in (".", "..") and not name.endswith((" ", "."))
            and not re.search(r'[<>:"/\\|?*\x00-\x1f]', name) and not PureWindowsPath(name).is_reserved(),
            f"{path}: invalid execution folder basename {name!r}")
    return name


def measuring(probe):
    result = select(probe, "ballCentreF orientationAbcDeg appliedCalibration", "measuring")
    numbers(result["ballCentreF"], "measuring.ballCentreF")
    if result["orientationAbcDeg"] is not None:
        numbers(result["orientationAbcDeg"], "measuring.orientationAbcDeg")
    original = result["appliedCalibration"]
    if original is None:
        return result

    path = "measuring.appliedCalibration"
    applied = select(original, "source sphereCentreB gauge statistics", path)
    require(basename(applied["source"], path + ".source").strip() != "manual", f"{path}.source: manual TCP")
    numbers(applied["sphereCentreB"], path + ".sphereCentreB")
    dimensions = "radiusG1Mm radiusG2Mm referenceLengthMm"
    gauge = select(applied["gauge"], dimensions + " reference", path + ".gauge")
    for key in dimensions.split():
        positive(gauge[key], f"{path}.gauge.{key}")
    text(gauge["reference"], path + ".gauge.reference")
    stats = select(applied["statistics"], "quantile95 repeatability setsOutsideBound setCount", path + ".statistics")
    for key in ("quantile95", "repeatability"):
        positive(stats[key], f"{path}.statistics.{key}")
    outside = integer(stats["setsOutsideBound"], path + ".statistics.setsOutsideBound", 0)
    require(outside <= integer(stats["setCount"], path + ".statistics.setCount"),
            f"{path}.statistics.setsOutsideBound exceeds setCount")
    applied.update(gauge=gauge, statistics=stats)
    result["appliedCalibration"] = applied
    return result


def rough_input(document, model, owner):
    data = document["observations"]
    require(data["source"] == "measured" and data["model"] == model and data.get("workpieceId", owner) == owner,
            f"{model}: roughInput is not measured for this model and owner {owner}")
    points = data["roughPoints"]
    if owner != SPHERE:
        points = select(points, "X Y Z", f"{model}.roughPoints")
    for group in ([points] if owner == SPHERE else points.values()):
        require(isinstance(group, list) and len(group) >= (4 if owner == SPHERE else 3),
                f"{model}: incomplete roughPoints")
        for point in group:
            numbers(point, f"{model}.roughPoints")
    return {"file": text(document["file"], f"{model}.roughInput.file"),
            "ballRadiusMm": positive(data["ballRadiusMm"], f"{model}.ballRadiusMm"), "points": points}


def planar(definition, revision):
    require(definition["method"] == "planar", "planar.method: expected planar")
    require(definition["modelSha256"] == revision, "planar.modelSha256 differs from owner CAD revision")
    group = integer(definition["group"], "planar.group")
    require(group in (1, 2), "planar.group: expected G1 or G2")
    planes = []
    require(isinstance(definition["planes"], list) and len(definition["planes"]) == 3, "planar: expected X/Y/Z planes")
    for axis, plane in zip("XYZ", definition["planes"]):
        role = axis + "Plane"
        require(plane["role"] == role, f"planar: expected {role}")
        grid = select(plane, "faceIndex reversed countsUV marginsMmLeftTopBottomRight skippedUV", role)
        integer(grid["faceIndex"], role + ".faceIndex")
        require(type(grid["reversed"]) is bool, f"{role}.reversed: expected boolean")
        for count in numbers(grid["countsUV"], role + ".countsUV", 2):
            integer(count, role + ".countsUV", 2)
        require(min(numbers(grid["marginsMmLeftTopBottomRight"], role + ".marginsMmLeftTopBottomRight", 4)) >= 0,
                f"{role}: negative margin")
        require(isinstance(grid["skippedUV"], list), f"{role}.skippedUV: expected list")
        for pair in grid["skippedUV"]:
            for index in numbers(pair, role + ".skippedUV", 2):
                integer(index, role + ".skippedUV")
        flags = plane["autoSpacingUV"]
        require(isinstance(flags, list) and len(flags) == 2 and all(type(b) is bool for b in flags),
                f"{role}.autoSpacingUV: expected two booleans")
        pitches = numbers(plane["spacingMmUV"], role + ".spacingMmUV", 2)
        grid["spacingMmUV"] = [None if auto else positive(pitch, role + ".spacingMmUV")
                               for auto, pitch in zip(flags, pitches)]
        planes.append(grid)
    return {"group": group, "searchFeedMmS": positive(definition["searchFeedMmS"], "planar.searchFeedMmS"),
            "planes": planes}


def digest(value, path):
    require(re.fullmatch("[0-9a-f]{64}", text(value, path)), f"{path}: invalid SHA-256")
    return value


def planar_owner(owner, gauge):
    if not gauge and owner is None:
        return None
    key, cad = owner["id"], owner["cad"]
    file = text(cad["file"], "cad.file")
    if gauge:
        require(key == GAUGE and file in ("EG22.brep", "@cad/EG22.brep"), "wrong EG22 owner or CAD")
        if "firstUse" in owner:
            require(not {"placement", "planar"} & owner.keys(), "EG22: firstUse conflicts with placement or grid")
            first = owner["firstUse"]
            return None if first is None else {"roughInput": rough_input(first, "EG22", key)}
        require(owner["model"] == "EG22" and cad["fileSha256"] == cad["modelSha256"], "wrong EG22 model or bytes")
    else:
        require("firstUse" not in owner, "workpiece: firstUse cannot establish a placement")
        try:
            identity = uuid.UUID(text(key, "workpiece.id"))
        except ValueError as error:
            raise ValueError(f"workpiece.id: invalid UUID {key!r}") from error
        require(identity.int, "workpiece.id: null UUID")
        require(Path(file).suffix.lower() in (".step", ".stp"), f"not a STEP file: {file}")

    model = text(owner["model"], "model")
    revision = digest(cad["modelSha256"], model + ".cad.modelSha256")
    record = owner["placement"]
    matrix = record["workpieceInBase"]
    require(isinstance(matrix, list) and len(matrix) == 4 and matrix[3] == [0, 0, 0, 1],
            f"{model}.placement.workpieceInBase: expected four rows ending in [0,0,0,1]")
    for row in matrix:
        numbers(row, model + ".placement.workpieceInBase", 4)
    placement_revision = integer(record["revision"], model + ".placement.revision")
    result = {"roughInput": rough_input(record["roughInput"], model, key),
              "cad": {"modelSha256": revision}, "placement": {"workpieceInBase": matrix}}
    raw = cad.get("fileSha256")
    if record["state"] == "precise":
        scan = record["scanEvidence"]
        inputs = scan["inputs"]
        require(scan["source"] == "measured", f"{model}: Scan source is not measured")
        require(scan["workpieceId"] == key == inputs["workpiece_id"], f"{model}: Scan owner differs from {key}")
        require(scan["model"] == model == inputs["workpiece_model"], f"{model}: conflicting Scan model")
        require(inputs["model_sha256"] == revision, f"{model}: conflicting Scan CAD revision")
        require(integer(inputs["placement_revision"], "inputs.placement_revision") + 1 == placement_revision,
                f"{model}: Scan did not use the preceding placement revision")
        evidence = {"session_folder": text(scan["session_folder"], model + ".scanEvidence.session_folder")}
        if gauge:
            rows = scan["observations"]
            require(isinstance(rows, list) and rows, "EG22: missing measured Scan observations")
            evidence["observations"] = [numbers([row[k] for k in "XYZ"], f"EG22 observation {i}")
                                        for i, row in enumerate(rows, 1)]
        else:
            sampled = inputs.get("step_file_sha256")
            require(raw is None or sampled is None or raw == sampled, "workpiece: conflicting STEP byte digests")
            if raw is None:
                raw = sampled
        result["placement"]["scanEvidence"] = evidence
    else:
        require(record["state"] == "rough" and "scanEvidence" not in record, f"{model}: invalid placement state or Scan")
    if not gauge:
        result["id"] = key
        result["cad"]["file"] = file
        if raw is not None:
            digest(raw, "workpiece.cad.fileSha256")
    if owner["planar"] is not None:
        result["planar"] = planar(owner["planar"], revision)
    return result


def rough_fit(rough):
    # Only the original active Rough centre was implicit. Match centerPoints and fitSphere.
    try:
        import numpy as np
    except ImportError as error:
        raise ValueError("SPH25 roughFit requires NumPy for the missing accepted fit") from error
    points = np.asarray(rough["points"], dtype=float)
    with np.errstate(over="raise", invalid="raise"):
        offsets = points - points[0]
        mean = offsets.mean(axis=0)
        centered = offsets - mean
        system = np.column_stack((2 * centered, np.ones(len(points))))
        try:
            solution, _, _, singular = np.linalg.lstsq(system, (centered ** 2).sum(axis=1), rcond=None)
        except np.linalg.LinAlgError as error:
            raise ValueError(f"SPH25 roughFit: {error}") from error
        require(np.isfinite(singular).all() and singular[0] > 0 and singular[3] >= 1e-9 * singular[0],
                "SPH25 roughFit: degenerate measurements")
        center = points[0] + mean + solution[:3]
        squared = solution[3] + solution[:3] @ solution[:3]
        require(np.isfinite(squared) and squared > 0, "SPH25 roughFit: invalid squared radius")
        radius = math.sqrt(squared)
        require(radius > rough["ballRadiusMm"], "SPH25 roughFit: fitted radius must exceed ruby radius")
        residuals = np.linalg.norm(points - center, axis=1) - radius
        rms = math.sqrt(np.mean(residuals ** 2))
        require(np.isfinite(center).all() and math.isfinite(rms), "SPH25 roughFit: nonfinite centre or RMS")
    return {"source": "roughFit", "centerB": center.tolist(), "ballCenterRadiiMm": [radius], "fitRmsMm": rms}


def archive_entry(path, directory=False):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return False
    expected = stat.S_ISDIR if directory else stat.S_ISREG
    redirected = os.name == "nt" and info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT
    require(expected(info.st_mode) and not redirected, f"unexpected archive path or link: {path}")
    return True


def sphere_rows(path, total):
    required = {"touch", "group", "x_mm", "y_mm", "z_mm", "radial_residual_mm"}
    previous = 0
    touch = 0
    with path.open(encoding="utf-8-sig", newline="") as source:
        reader = csv.reader(source, delimiter=";", strict=True)
        header = next(reader, [])
        require(required <= set(header) and len(set(header)) == len(header) and all(header),
                f"{path}: missing or ambiguous observation columns")
        for touch, values in enumerate(reader, 1):
            where = f"{path}:{reader.line_num}"
            require(len(values) == len(header), f"{where}: wrong column count")
            row = dict(zip(header, values))
            require(touch <= total and row["touch"] == str(touch), f"{where}: expected touch {touch} of {total}")
            require(row["group"] in ("1", "2"), f"{where}: expected G1 or G2")
            group = int(row["group"])
            require(previous <= group <= previous + 1, f"{where}: expected G1 followed by G2")
            previous = group
            try:
                require(all("_" not in row[key] for key in required), "invalid number")
                point = numbers([float(row[k]) for k in ("x_mm", "y_mm", "z_mm")], "XYZ")
                residual = float(row["radial_residual_mm"])
            except ValueError as error:
                raise ValueError(f"{where}: {error}") from error
            yield point, group, residual
    require(touch == total, f"{path}: expected {total} touches, got {touch}")
    require(previous == 2, f"{path}: missing G2 observations")


def sphere_import(records, scan, sphere):
    name = basename(scan["session_folder"].replace("\\", "/").rstrip("/").rsplit("/", 1)[-1],
                    "sphere.scanEvidence.session_folder")
    job = text(scan["job_id"], "sphere.scanEvidence.job_id")
    if records is None:
        return None, {}, f"no --records supplied for {name}"
    folder = records / name
    manifest = folder / "session.json"
    csv_path = folder / "observations.csv"
    for path in (records, folder, manifest):
        if not archive_entry(path, directory=path != manifest):
            return None, {}, f"missing {path}"
    session = read(manifest)
    require(session.get("job_id") == job, f"{manifest}: expected accepted job {job}, got {session.get('job_id')!r}")
    require(session.get("kind") == "scan", f"{manifest}: expected kind scan")
    require(session.get("outcome") == "ok", f"{manifest}: expected outcome ok, got {session.get('outcome')!r}")
    require("error" in session and session["error"] in ("", None), f"{manifest}: nonempty or missing error field")
    inputs = select(session.get("inputs"), "target groups touches contact_distances_mm", f"{manifest}: inputs")
    require(inputs["target"] == "SPH25", f"{manifest}: expected target SPH25")
    require(numbers(inputs["groups"], f"{manifest}: inputs.groups", 2) == [1, 2], f"{manifest}: expected G1 and G2")
    total = integer(inputs["touches"], f"{manifest}: inputs.touches", 2)
    distances = numbers(inputs["contact_distances_mm"], f"{manifest}: inputs.contact_distances_mm", 2)
    require(min(distances) > sphere["radiusMm"], f"{manifest}: contact distances must exceed SPH25 radius")
    result = select(session.get("result"), "sphere_centre_b_mm", f"{manifest}: result")
    center = numbers(result["sphere_centre_b_mm"], f"{manifest}: result.sphere_centre_b_mm")
    active = sphere["centre"]["source"] == "scan"
    if active:
        require(center == sphere["centre"]["centerB"], f"{manifest}: fit differs from accepted Scan centre")
    if not archive_entry(csv_path):
        return None, {}, f"missing {csv_path}"

    points = []
    squares = 0.0
    for point, group, residual in sphere_rows(csv_path, total):
        # The recorder writes 17 significant digits. Allow for different norm evaluation order.
        expected = math.dist(point, center) - distances[group - 1]
        require(math.isfinite(residual) and abs(residual - expected) <= 1e-12,
                f"{csv_path}: radial_residual_mm conflicts with G{group} fit at touch {len(points) + 1}")
        points.append(point)
        if active:
            squares += residual * residual
    fit = {"ballCenterRadiiMm": distances, "fitRmsMm": math.sqrt(squares / total)} if active else {}
    return points, fit, f"imported {len(points)} observations from {folder}"


def sphere(saved, applied, records):
    require(saved["id"] == SPHERE, "wrong SPH25 owner")
    first = "firstUse" in saved
    if first:
        require(not {"roughInput", "centre", "scanEvidence"} & saved.keys(), "SPH25: conflicting firstUse and placement")
        if saved["firstUse"] is None:
            return None, "unplaced"
    document = saved["firstUse" if first else "roughInput"]
    data = document["observations"]
    rough = rough_input(document, "SPH25", SPHERE)
    result = {"radiusMm": positive(data["sphereDiameter"], "sphereDiameter") / 2,
              "strutRadiusMm": positive(data["strutDiameter"], "strutDiameter") / 2,
              "strutRecessMm": positive(data["strutRecess"], "strutRecess"), "roughInput": rough}
    require(result["strutRecessMm"] < data["sphereDiameter"], "strutRecess must be smaller than sphereDiameter")
    if first:
        return result, "first-use inputs only"

    centre, scan = saved["centre"], saved["scanEvidence"]
    source = centre["source"]
    if source == "roughFit":
        require(scan is None and len(centre) == 1, "SPH25: conflicting Rough fit and stored result or Scan")
        result["centre"] = rough_fit(rough)
        return result, "Rough fit, no Scan"
    require(source in ("scan", "calibration"), "SPH25: unknown centre.source")
    result["centre"] = {"source": source, "centerB": numbers(centre["centerB"], "sphere.centre.centerB")}
    if source == "calibration":
        origin = text(centre["calibrationId"], "sphere.centre.calibrationId")
        if applied is not None and origin == applied["source"]:
            require(centre["centerB"] == applied["sphereCentreB"], "SPH25: conflicting calibration centre")
        if scan is None:
            return result, "calibration centre, no Scan"
    require(isinstance(scan, dict), "SPH25: missing accepted Scan reference")
    folder = text(scan["session_folder"], "sphere.scanEvidence.session_folder")
    points, fit, status = sphere_import(records, scan, result)
    result["scanEvidence"] = {"session_folder": folder, "observations": points}
    result["centre"].update(fit)
    return result, status


def prepare(state, records):
    require(type(state.get("version")) is int and state["version"] == 1,
            "expected original installation state (version 1), not intermediate or prepared output")
    table = select(state["table"], "centerB lengthX widthY", "table")
    numbers(table["centerB"], "table.centerB")
    for key in ("lengthX", "widthY"):
        positive(table[key], "table." + key)
    spindle = select(state["spindle"], "erInFlange tcpInEr", "spindle")
    for key, pose in spindle.items():
        numbers(pose, "spindle." + key, 6)
    probe = measuring(state["measuring"])
    gauge = planar_owner(state["endGauge"], True)
    workpiece = planar_owner(state["workpiece"], False)
    fixture, status = sphere(state["sphere"], probe["appliedCalibration"], records)
    folders = set()
    for owner in (fixture, gauge, workpiece):
        if owner and (scan := owner.get("placement", owner).get("scanEvidence")):
            folder = PureWindowsPath(scan["session_folder"])
            require(folder not in folders, f"multiple owners claim the same Scan execution: {folder}")
            folders.add(folder)
    return {"table": table, "spindle": spindle, "measuring": probe, "sphere": fixture,
            "endGauge": gauge, "workpiece": workpiece}, status


def publish(state, destination):
    content = json.dumps(state, separators=(",", ":"), ensure_ascii=False, allow_nan=False).encode("utf-8")
    destination.parent.mkdir(parents=True, exist_ok=True)
    tmp = tempfile.NamedTemporaryFile(dir=destination.parent, prefix=".application_state-", delete=False)
    path = Path(tmp.name)
    try:
        with tmp:
            tmp.write(content)
            tmp.flush()
            os.fsync(tmp.fileno())
        # Both operations refuse a name created by another publisher during staging.
        if os.name == "nt":
            os.rename(path, destination)
        else:
            os.link(path, destination)
    finally:
        path.unlink(missing_ok=True)
    return len(content)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--from-state", type=Path, required=True, help="copied original application_state.json")
    parser.add_argument("--records", type=Path, help="same installation's copied records root for SPH25 only")
    parser.add_argument("--output", type=Path, required=True, help="new file outside records, never overwritten")
    args = parser.parse_args()
    source, destination = args.from_state, args.output
    try:
        require(source.name == "application_state.json", "expected application_state.json input")
        require(not os.path.lexists(destination), f"destination already exists: {destination}")
        if args.records is not None:
            require(not destination.resolve().is_relative_to(args.records.resolve()), "output belongs outside records")
        size = source.stat().st_size
        state, status = prepare(read(source), args.records)
        written = publish(state, destination)
    except KeyError as error:
        parser.exit(1, f"{source}: missing required field {error}\n")
    except (OSError, ValueError, TypeError, AttributeError, ArithmeticError, csv.Error, RuntimeError) as error:
        parser.exit(1, f"{source}: preparation refused: {error}\n")
    print(f"Source: {source} ({size} bytes)\nPrepared: {destination} ({written} bytes)")
    for name in ("endGauge", "workpiece"):
        placement = (state[name] or {}).get("placement")
        print(f"{name}: placed" if placement else f"{name}: unplaced")
    scan = (state["endGauge"] or {}).get("placement", {}).get("scanEvidence")
    print(f"EG22 Scan observations: {len(scan['observations']) if scan else 0}")
    print(f"SPH25: {status}")


if __name__ == "__main__":
    main()
