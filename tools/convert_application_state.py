"""Provision application_state.json from one stopped installation's settings copy."""

import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import sys
import tempfile
import uuid
from datetime import datetime


GAUGE = "fixture:end-gauge"
SPHERE = "fixture:sphere"
ROLES = ("XPlane", "YPlane", "ZPlane")
GAUGE_FACES = ("wide", "end", "top")


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate JSON key {key!r}")
        result[key] = value
    return result


def read(path, versions=()):
    try:
        with path.open(encoding="utf-8-sig") as source:
            data = json.load(source, object_pairs_hook=unique_object)
        require(isinstance(data, dict), "expected a JSON object")
        if versions:
            require(type(data.get("version")) is int and data["version"] in versions,
                    f"unsupported version (expected {versions})")
        # Also rejects non-finite numbers in opaque historical measurement inputs.
        json.dumps(data, allow_nan=False)
        return data
    except ValueError as error:
        raise ValueError(f"{path}: {error}") from error


def read_optional(path, versions, empty):
    try:
        return read(path, versions)
    except FileNotFoundError:
        if os.path.lexists(path):
            raise
        print(f"No {path}; no saved records from this store.", file=sys.stderr)
        return empty


def fields(data, names):
    require(isinstance(data, dict), f"expected object containing {names}")
    return {key: data[key] for key in names.split()}


def known(data, names):
    require(isinstance(data, dict), "expected a JSON object")
    extra = data.keys() - names.split()
    require(not extra, f"unrecognized fields: {sorted(extra)}; resolve before conversion")


def string(value):
    require(isinstance(value, str) and value.strip(), f"expected nonempty text, got {value!r}")
    return value


def digest(value):
    require(re.fullmatch("[0-9a-f]{64}", string(value)), f"invalid SHA-256: {value!r}")
    return value


def identifier(value):
    require(uuid.UUID(string(value)).int != 0, "null UUID")
    return value


def integer(value, minimum=1):
    require(type(value) is int and minimum <= value <= 2147483647,
            f"expected integer >= {minimum}, got {value!r}")
    return value


def numbers(values, size):
    require(isinstance(values, list) and len(values) == size and
            all(type(v) in (int, float) and math.isfinite(v) for v in values),
            f"expected {size} finite numbers, got {values!r}")
    return values


def positive(value):
    numbers([value], 1)
    require(value > 0, f"expected positive number, got {value!r}")
    return value


def frame(rows):
    require(len(rows) == 4 and numbers(rows[3], 4) == [0, 0, 0, 1], "invalid transform last row")
    x, y, z = (numbers(row, 4)[:3] for row in rows[:3])
    for a in (x, y, z):
        require(abs(sum(t * t for t in a) - 1) <= 1e-9, "transform axis is not unit length")
    for a, b in ((x, y), (y, z), (z, x)):
        require(abs(sum(u * v for u, v in zip(a, b))) <= 1e-9, "transform axes are not orthogonal")
    cross = (x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0])
    require(abs(sum(a * b for a, b in zip(cross, z)) - 1) <= 1e-9, "transform basis is not right-handed")
    return rows


def asset(ref, dirs):
    path = string(ref).replace(os.sep, "/")
    for prefix, root in (("@cad/", dirs.cad), ("@source/", dirs.source)):
        if path.startswith(prefix):
            return Path(os.path.abspath(root / path[len(prefix):]))
    return Path(os.path.abspath(dirs.settings / path))


def rough(data, model, sphere_input):
    version = integer(data["version"])
    # Older E6POS rows do not establish measurement provenance by their shape alone.
    require(data.get("source") == "measured", f"{model}: rough input is not identified as measured")
    require(version in (1, 2), f"{model}: unsupported rough input v{version}")
    if version == 2:
        require(data["model"] == model, f"rough input does not belong to {model}")
        positive(data["ballRadiusMm"])
    elif not sphere_input:
        require(model == "EG22" and data["model"] == "GE-22", "unexpected legacy gauge model")
        positive(data["ballRadiusMm"])
    points = data["roughPoints"]
    if sphere_input:
        diameter = positive(data["sphereDiameter"])
        positive(data["strutDiameter"])
        require(positive(data["strutRecess"]) < diameter, "invalid sphere strut recess")
        require(isinstance(points, list) and len(points) >= 4, "missing sphere rough points")
        groups = [points]
    elif version == 2:
        groups = [points[axis] for axis in "XYZ"]
    else:
        require(all(p["face"] in GAUGE_FACES for p in points), "unknown gauge face")
        groups = [[p for p in points if p["face"] == face] for face in GAUGE_FACES]
    for group in groups:
        require(isinstance(group, list) and len(group) >= 3, f"{model}: missing rough points")
        for point in group:
            numbers([point[k] for k in "XYZ"] if version == 1 else point, 3)


def measured_input(ref, embedded, model, dirs, *, sphere_input=False):
    path = asset(ref, dirs)
    try:
        original = read(path)
    except FileNotFoundError:
        if embedded is None:
            raise
        print(f"Unavailable measurement file {path}; retaining accepted embedded observations.", file=sys.stderr)
    else:
        require(embedded is None or original == embedded, f"{path}: differs from accepted rough observations")
        embedded = original
    rough(embedded, model, sphere_input)
    return {"file": ref, "observations": embedded}


def calibration(primary, radius):
    require(string(primary["source"]) != "manual", "manual TCP cannot supply applied compensation")
    numbers(primary["ballCentreF"], 3)
    numbers(primary["sphereCentreB"], 3)
    positive(radius)
    for key in ("contactVertical", "contactHorizontal"):
        require(positive(primary[key]) > radius, f"{key} must exceed reference sphere radius")
    if "gauge" in primary:
        gauge = primary["gauge"]
        for key in ("radiusG1Mm", "radiusG2Mm", "referenceLengthMm"):
            positive(gauge[key])
        string(gauge["jobId"])
        string(gauge["reference"])
        integer(gauge["touches"])


def measuring(probe, dirs):
    primary = probe.get("primary", {})
    known(primary, "source ballCentreF sphereCentreB referenceSphereRadiusMm contactVertical contactHorizontal gauge")
    xyz = primary.get("ballCentreF", dirs.measuring_xyz)
    require(xyz is not None, "no saved measuring TCP; supply --measuring-xyz from this installation")
    if dirs.measuring_xyz is not None:
        require(xyz == dirs.measuring_xyz, "supplied measuring XYZ disagrees with primary")
    result = {"ballCentreF": numbers(xyz, 3), "orientationAbcDeg": None, "appliedCalibration": None}
    if "source" in primary and primary["source"] != "":
        result["tcpSource"] = string(primary["source"])
    if dirs.measuring_abc is not None:
        result["orientationAbcDeg"] = numbers(dirs.measuring_abc, 3)
    if "sphereCentreB" in primary:
        numbers(primary["sphereCentreB"], 3)
    if "referenceSphereRadiusMm" in primary:
        positive(primary["referenceSphereRadiusMm"])
    for key in ("contactVertical", "contactHorizontal"):
        if key in primary:
            positive(primary[key])
    manual = primary.get("source", "") in ("", "manual")
    distances = {"contactVertical", "contactHorizontal", "gauge"} & primary.keys()
    if not distances or (manual and probe["version"] == 1 and "gauge" not in primary):
        return result
    require("gauge" not in primary or "referenceSphereRadiusMm" in primary,
            "applied gauge calibration lacks its reference sphere radius")
    radius = primary.get("referenceSphereRadiusMm", 12.5)
    calibration(primary, radius)
    applied = fields(primary, "source sphereCentreB contactVertical contactHorizontal")
    applied["referenceSphereRadiusMm"] = radius
    if "gauge" in primary:
        applied["gauge"] = primary["gauge"]
    summary = probe.get("lastCalibration", {})
    if summary.get("id") == primary["source"]:
        for key in ("ballCentreF", "sphereCentreB", "contactVertical", "contactHorizontal", "gauge"):
            require(primary.get(key) == summary.get(key), f"same calibration ID, conflicting {key}")
        require(summary.get("referenceSphereRadiusMm", 12.5) == radius, "conflicting reference sphere radius")
        stats = fields(summary, "verificationSphereCentreB quantile95 repeatability smallestSingularValue "
                                "calibrationTouches verificationTouches setsOutsideBound setCount")
        numbers(stats["verificationSphereCentreB"], 3)
        for key in ("quantile95", "repeatability", "smallestSingularValue"):
            positive(stats[key])
        for key in ("calibrationTouches", "verificationTouches", "setsOutsideBound", "setCount"):
            integer(stats[key], 0)
        require(stats["setsOutsideBound"] <= stats["setCount"], "more outlying sets than measured sets")
        applied["statistics"] = stats
    else:
        print(f"No matching statistics for applied calibration {primary['source']}.", file=sys.stderr)
    result["appliedCalibration"] = applied
    return result


def sphere(probe, dirs):
    saved = probe.get("spherePlacement")
    if "spherePlacement" not in probe:
        require(dirs.prior_sphere is None, "no current SPH25 placement to associate with prior scan")
        return {"id": SPHERE, "firstUse": first_use("SPH25", dirs)}
    known(saved, "file observations centerB calibrationId scan")
    require(isinstance(saved["observations"], dict), "SPH25: missing accepted rough observations")
    result = measured_input(saved["file"], saved["observations"], "SPH25", dirs, sphere_input=True)
    centre = {"source": "roughFit"}
    scan = saved.get("scan")
    if "centerB" in saved:
        centre["centerB"] = numbers(saved["centerB"], 3)
        require(("scan" in saved) != ("calibrationId" in saved), "SPH25: ambiguous centre source")
        if "scan" in saved:
            centre["source"] = "scan"
        else:
            centre.update(source="calibration", calibrationId=string(saved["calibrationId"]))
            applied = probe.get("primary", {})
            if applied.get("source") == saved["calibrationId"]:
                require(applied["sphereCentreB"] == centre["centerB"], "SPH25: conflicting calibration centre")
    else:
        require("scan" not in saved and "calibrationId" not in saved, "SPH25: missing accepted centre")
    if dirs.prior_sphere is not None:
        prior = read(dirs.prior_sphere, (1, 2, 3, 4))["spherePlacement"]
        require(centre["source"] == "calibration" and "calibrationId" not in prior
                and asset(prior["file"], dirs) == asset(saved["file"], dirs)
                and prior["observations"] == result["observations"], "prior sphere scan is not for this placement")
        numbers(prior["centerB"], 3)
        scan = prior["scan"]
    if centre["source"] == "scan" or dirs.prior_sphere is not None:
        known(scan, "job_id session_folder")
        string(scan["session_folder"])
        scan_id(scan["job_id"])
    return {"id": SPHERE, "roughInput": result, "centre": centre, "scanEvidence": scan}


def first_use(model, dirs):
    ref = model + "_rough.json"
    try:
        return measured_input(ref, None, model, dirs, sphere_input=model == "SPH25")
    except FileNotFoundError:
        if os.path.lexists(asset(ref, dirs)):
            raise
        return None


def scan_id(value):
    require(string(value).startswith("scan_"), f"invalid scan ID {value!r}")
    identifier(value[5:])


def precise(record, key):
    obs = record["observations"]
    inputs = obs["inputs"]
    require(obs["source"] == "measured" and obs["workpieceId"] == key == inputs["workpiece_id"]
            and inputs["model_sha256"] == record["modelSha256"], f"{key}: wrong scan owner, CAD or source")
    scan_id(obs["job_id"])
    string(obs["session_folder"])
    acquired = datetime.fromisoformat(string(obs["acquired_at"]).replace("Z", "+00:00"))
    require(acquired.utcoffset() is not None, "scan acquisition time has no timezone")
    identifier(inputs["refine_job_id"])
    integer(inputs["refine_job_revision"])
    version = integer(obs["version"])
    require((version == 2 and obs["model"] == record["model"]) or
            (version == 1 and key == GAUGE and obs["model"] == "GE-22"), "wrong observation model/version")
    if "mounting" in inputs:
        mount = inputs["mounting"]
        require(integer(inputs["placement_revision"]) + 1 == record["revision"] and
                inputs["workpiece_model"] == record["model"], "scan does not precede this placement revision")
    else:
        require(key == GAUGE, "missing sampled STEP mounting")
        mount = {"source": inputs["gauge_source"], "observations_sha256": inputs["gauge_observations_sha256"],
                 "workpiece_in_base": inputs["gauge_workpiece_in_base"]}
    require(mount["source"] == "measured", "sampled mounting was not measured")
    digest(mount["observations_sha256"])
    frame(mount["workpiece_in_base"])
    setup = inputs["measuring_setup"]
    primary = setup["primary"]
    tool = numbers(inputs["tool_xyzabc"], 6)
    require(not setup.get("settings_error") and "scan_setup_error" not in inputs
            and primary["ballCentreF"] == tool[:3], "invalid sampled measuring setup")
    string(inputs["robot_model"])
    string(setup["probe"])
    radius = inputs["sphere_radius_mm"] if version == 1 else primary["referenceSphereRadiusMm"]
    calibration(primary, radius)
    if version == 1:
        require("gauge" not in primary and primary["sphereCentreB"] == inputs["sphere_centre_b_mm"],
                "inconsistent historical sphere compensation")
    if "live_sphere" in inputs and version == 2:
        obstacle = inputs["live_sphere"]
        numbers(obstacle["centre_b_mm"], 3)
        positive(obstacle["strut_radius_mm"])
        require(positive(obstacle["strut_recess_mm"]) < 2 * positive(obstacle["radius_mm"]),
                "invalid sampled sphere clearance")
    group = integer(inputs["group"])
    require(group in (1, 2), "unknown sampled probe group")
    if "gauge" in primary:
        effective = primary["gauge"][f"radiusG{group}Mm"]
        basis = "EG22"
    else:
        effective = primary[("contactVertical", "contactHorizontal")[group - 1]] - radius
        basis = "sphere-derived"
    if "gauge" in primary or "compensation_basis" in inputs or "calibration_id" in inputs:
        require(inputs["compensation_basis"] == basis and inputs["calibration_id"] == primary["source"],
                "sampled compensation provenance differs from sampled primary")
    require(positive(obs["physicalBallRadiusMm"]) == setup["ball_radius_mm"] and
            (version == 1 or inputs["ball_radius_mm"] == obs["physicalBallRadiusMm"]) and
            effective == obs["compensationRadiusMm"] == inputs["compensation_radius_mm"], "sampled radius mismatch")
    faces = GAUGE_FACES if key == GAUGE else ROLES
    cells = {face: set() for face in faces}
    indices = {}
    previous_step = 0
    for touch, row in enumerate(obs["observations"], 1):
        numbers([row[k] for k in "XYZ"], 3)
        face = row["face"]
        cell = (integer(row["u"]), integer(row["v"]))
        index = integer(row["sourceFace"])
        require(integer(row["touch"]) == touch and face in cells and cell not in cells[face]
                and indices.setdefault(face, index) == index, "invalid touch order, face or repeated cell")
        cells[face].add(cell)
        if "mounting" in inputs:
            step = integer(row["search_step"])
            require(previous_step < step <= integer(inputs["steps"]), "invalid SEARCH step")
            previous_step = step
    counts = [len(cells[face]) for face in faces]
    require(min(counts) >= 3 and len(set(indices.values())) == 3 and counts == obs["expected_counts"]
            and sum(counts) == inputs["touches"], "invalid sampled face or touch counts")


def placement(key, record, dirs):
    gauge = key == GAUGE
    if not gauge:
        identifier(key)
    integer(record["revision"])
    require(record["datumCorrespondence"] == "Native XYZ", "invalid placement datum convention")
    model = string(record["model"])
    revision = digest(record["modelSha256"])
    cad = record["modelFile"]
    if gauge:
        require(model == "EG22" and cad == "EG22.brep", "wrong built-in EG22 model")
        cad = "@cad/EG22.brep"
    path = asset(cad, dirs)
    require(gauge or path.suffix.lower() in (".step", ".stp"), f"not a STEP file: {path}")
    require(record["state"] in ("rough", "precise"), "unknown placement state")
    accepted = fields(record, "revision state workpieceInBase")
    frame(accepted["workpieceInBase"])
    byte_hash = revision if gauge else None
    require(isinstance(record["legacyMountings"], list), "invalid historical mounting list")
    for alias in record["legacyMountings"]:
        digest(alias)
    if record["state"] == "precise":
        precise(record, key)
        accepted["scanEvidence"] = record["observations"]
        if not gauge:
            byte_hash = digest(accepted["scanEvidence"]["inputs"]["step_file_sha256"])
        points = record["roughInput"]
    else:
        require("roughInput" not in record, "competing Rough observation sets")
        points = record["observations"]
    if "workpieceId" in points:
        require(points["workpieceId"] == key, "rough observations belong to another instance")
    accepted["roughInput"] = measured_input(record["roughFile"], points, model, dirs)
    try:
        with path.open("rb") as source:
            actual = hashlib.file_digest(source, "sha256").hexdigest()
        if byte_hash:
            require(byte_hash == actual, f"{path}: file bytes differ from saved CAD")
        else:
            print(f"{path}: no historical STEP byte digest; native import revision must be checked.", file=sys.stderr)
    except FileNotFoundError:
        if gauge:
            raise
        print(f"Unavailable CAD {path}; retaining original owner and revision.", file=sys.stderr)
    return {"id": key, "model": model, "cad": {"file": cad, "modelSha256": revision, "fileSha256": byte_hash},
            "placement": accepted, "planar": None}


def planar(job):
    require(job["method"] == "byThreePlanes" and job["coordinateConvention"] == "workpiece-metric-grid-v1",
            "unknown grid method or convention")
    planes = job["planes"]
    require(isinstance(planes, list) and len(planes) == 3, "expected three grid planes")
    saved = []
    faces = set()
    total = 0
    for role, plane in zip(ROLES, planes):
        data = fields(plane, "role faceIndex reversed countsUV autoSpacingUV spacingMmUV marginsMmLeftTopBottomRight skippedUV")
        face = integer(data["faceIndex"])
        require(data["role"] == role and face not in faces and type(data["reversed"]) is bool,
                f"{role}: wrong role, duplicate face or invalid approach")
        faces.add(face)
        nu, nv = (integer(n, 2) for n in numbers(data["countsUV"], 2))
        require(len(data["autoSpacingUV"]) == 2 and all(type(b) is bool for b in data["autoSpacingUV"])
                and min(numbers(data["spacingMmUV"], 2)) > 0
                and min(numbers(data["marginsMmLeftTopBottomRight"], 4)) >= 0, f"{role}: invalid pitch or margins")
        skipped = set()
        require(isinstance(data["skippedUV"], list), f"{role}: invalid skippedUV")
        for pair in data["skippedUV"]:
            u, v = (integer(n) for n in numbers(pair, 2))
            require(u <= nu and v <= nv and (u, v) not in skipped, f"{role}: invalid skipped cell {pair}")
            skipped.add((u, v))
        included = nu * nv - len(skipped)
        require(included >= 3 and plane.get("includedCount", included) == included, f"{role}: wrong included count")
        total += included
        saved.append(data)
    require(job.get("includedCount", total) == total, "wrong total included count")
    return {"method": "planar", "modelSha256": digest(job["modelSha256"]), "planes": saved,
            "group": 2, "searchFeedMmS": 1}


def bind_jobs(jobs, owners, records, dirs):
    seen = set()
    require(isinstance(jobs, list), "jobs must be an array")
    for job in jobs:
        job_id = identifier(job["id"])
        require(uuid.UUID(job_id) not in seen, f"duplicate Refine Job {job_id}")
        seen.add(uuid.UUID(job_id))
        integer(job["revision"])
        frame(job["modelInBase"])
        revision = digest(job["modelSha256"])
        path = asset(job["modelPath"], dirs)
        mounting = digest(job["mountingId"])
        matches = []
        for key, owner in owners.items():
            evidence = records[key]["observations"].get("inputs", {})
            if evidence.get("refine_job_id") == job_id and "workpieceId" in job:
                require(job["workpieceId"] == key, f"{job_id}: saved owner conflicts with sampled owner {key}")
            if owner["cad"]["modelSha256"] != revision or asset(owner["cad"]["file"], dirs) != path:
                continue
            if "workpieceId" in job:
                matched = job["workpieceId"] == key
            else:
                sampled_mount = evidence.get("mounting", {}).get("observations_sha256", evidence.get("gauge_observations_sha256"))
                matched = (mounting in records[key].get("legacyMountings", []) or
                           (evidence.get("refine_job_id") == job_id and
                            evidence.get("refine_job_revision") == job["revision"] and mounting == sampled_mount))
            if matched:
                matches.append(owner)
        require(len(matches) == 1, f"job {job_id} ({path}): no unique physical owner with this CAD revision and mounting")
        owner = matches[0]
        require(owner["planar"] is None, f"competing Planar jobs for {owner['id']}, including {job_id}")
        definition = planar(job)
        obs = owner["placement"].get("scanEvidence", {})
        inputs = obs.get("inputs", {})
        if (inputs.get("refine_job_id"), inputs.get("refine_job_revision")) == (job_id, job["revision"]):
            labels = GAUGE_FACES if owner["id"] == GAUGE else ROLES
            for label, plane in zip(labels, definition["planes"]):
                nu, nv = plane["countsUV"]
                excluded = {tuple(cell) for cell in plane["skippedUV"]}
                rows = [r for r in obs["observations"] if r["face"] == label]
                require(len(rows) == nu * nv - len(excluded) and all(
                    r["sourceFace"] == plane["faceIndex"] and r["u"] <= nu and r["v"] <= nv
                    and (r["u"], r["v"]) not in excluded for r in rows),
                    f"{job_id}: {label} grid conflicts with measurements of this definition revision")
        owner["planar"] = definition


def convert(dirs):
    for directory in (dirs.settings, dirs.source, dirs.cad):
        require(directory.is_dir(), f"not an installation directory: {directory}")
    table = fields(read(dirs.settings / "table.json"), "centerB lengthX widthY")
    centre = numbers(table["centerB"], 3)
    for mid, key in zip(centre, ("lengthX", "widthY")):
        half = positive(table[key]) / 2
        lo, hi = numbers([mid - half, mid + half], 2)
        require(lo < hi, f"collapsed table bounds: {key}")
    spindle = fields(read(dirs.settings / "spindle_ee.json", (1,)), "erInFlange tcpInEr")
    for pose in spindle.values():
        numbers(pose, 6)
    probe = read_optional(dirs.settings / "probe_calibration.json", (1, 2, 3, 4), {"version": 4})
    known(probe, "version primary lastCalibration spherePlacement")
    records = read_optional(dirs.settings / "workpiece_placements.json", (1,), {"placements": {}})["placements"]
    require(isinstance(records, dict), "placements must be an object")
    blanks = records.keys() - {GAUGE}
    require(len(blanks) <= 1, f"competing workpiece IDs: {sorted(blanks)}")
    owners = {key: placement(key, record, dirs) for key, record in records.items()}
    jobs = read_optional(dirs.settings / "planar_probe_scans.json", (1,), {"jobs": []})["jobs"]
    bind_jobs(jobs, owners, records, dirs)
    gauge = owners.get(GAUGE)
    if gauge is None:
        gauge = {"id": GAUGE, "firstUse": first_use("EG22", dirs), "cad": {"file": "@cad/EG22.brep"}}
    workpiece = next((owner for key, owner in owners.items() if key != GAUGE), None)
    return {"version": 1, "table": table, "spindle": spindle, "measuring": measuring(probe, dirs),
            "sphere": sphere(probe, dirs), "endGauge": gauge, "workpiece": workpiece}


def publish(state, destination):
    # Both publication operations fail if another invocation has already created the destination.
    content = json.dumps(state, indent=2, ensure_ascii=False, allow_nan=False) + "\n"
    tmp = tempfile.NamedTemporaryFile(dir=destination.parent, prefix=".application_state-", delete=False)
    path = Path(tmp.name)
    try:
        with tmp:
            tmp.write(content.encode("utf-8"))
            tmp.flush()
            os.fsync(tmp.fileno())
        require(read(path, (1,)) == state, "staged JSON differs from validated state")
        if os.name == "nt":
            os.rename(path, destination)
        else:
            os.link(path, destination)
    finally:
        path.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--settings", type=Path, required=True, help="copied settings directory (also output location)")
    parser.add_argument("--source", type=Path, required=True, help="installation's source root for @source/")
    parser.add_argument("--cad", type=Path, required=True, help="installation's deployed resources/cad for @cad/")
    parser.add_argument("--measuring-xyz", type=float, nargs=3, help="accepted mm in flange if no saved ballCentreF")
    parser.add_argument("--measuring-abc", type=float, nargs=3, help="known current measuring orientation, degrees")
    parser.add_argument("--prior-sphere", type=Path, help="prior probe settings with accepted scan of the same unchanged sphere")
    dirs = parser.parse_args()
    destination = dirs.settings / "application_state.json"
    try:
        require(not os.path.lexists(destination), f"destination already exists: {destination}")
        state = convert(dirs)
        publish(state, destination)
    except (OSError, ValueError, KeyError, TypeError, AttributeError, OverflowError) as error:
        parser.exit(1, f"Conversion refused: {error}\n")
    print(destination)


if __name__ == "__main__":
    main()
