"""Materialize fixed, load-independent delays from the archived SemiSim calibrations."""
import json
import math
import re
import shutil
import tempfile
from collections import Counter
from fractions import Fraction
from pathlib import Path

RESOURCES = Path(__file__).resolve().parent / "resources"


def replay_performance(performance, rate, recorded=None):
    demand = performance["service_demand"]
    intrinsic = performance.get("intrinsic_delay", {"distribution": "fixed", "value": 0})
    if demand["distribution"] == "normal":
        if intrinsic != {"distribution": "fixed", "value": 0}:
            raise ValueError("Unexpected intrinsic delay on a fitted fallback")
        delay = {key: value / rate for key, value in demand.items() if key != "distribution"}
        delay["distribution"] = "normal"
    else:
        if demand["distribution"] != "empirical":
            raise ValueError("Expected empirical service demand")
        solo = [d / rate for d in demand["samples"]]
        if recorded is not None:
            # All individual samples, including numbered aliases, must agree with
            # the recorded distribution up to the operation's calibration scale.
            scale = solo[0] / recorded[0]
            if len(solo) != len(recorded) or not all(
                math.isclose(a, b * scale, rel_tol=0.00002, abs_tol=1e-9)
                for a, b in zip(solo, recorded)
            ):
                raise ValueError("Recorded distribution and calibration disagree")
        if intrinsic["distribution"] == "empirical":
            # Preserve the exact discrete convolution with the independent 4% wait.
            waits = intrinsic["samples"]
            weights = {v: Fraction(n, len(waits)) for v, n in Counter(waits).items()}
            denominator = math.lcm(*(w.denominator for w in weights.values()))
            samples = [s + wait for s in solo for wait, weight in weights.items()
                       for _ in range(int(weight * denominator))]
        elif intrinsic["distribution"] == "fixed":
            samples = [s + intrinsic["value"] for s in solo]
        else:
            raise ValueError("Unexpected intrinsic delay distribution")
        delay = {"distribution": "empirical", "samples": samples}
    return {"service_demand": {"distribution": "fixed", "value": 0}, "intrinsic_delay": delay}


def prepare(app):
    src = RESOURCES / f"{app}-multi-semi-sim"
    dest = RESOURCES / f"{app}-multi-semi-sim-replay"
    profiles = {p["name"]: p["latency"]["empirical_samples_s"]
                for p in json.loads((src / "operation_profiles.json").read_text(encoding="utf-8"))}
    policy = json.loads((src / "policy/pod_policy.json").read_text(encoding="utf-8"))
    count = 0
    for group in policy["pod_groups"]:
        if group["mode"] != "simulated":
            continue
        sim = group["simulated"]
        rate = min(sim["resource"]["capacity_cores"], sim["resource"].get("max_cores_per_request", 1))
        sim["performance"] = replay_performance(sim["performance"], rate)
        for op in sim["operations"]:
            name = re.sub(r"-\d+$", "", op["name"])
            perf = op["performance"]
            recorded = None if perf["service_demand"]["distribution"] == "normal" else profiles[name]
            op["performance"] = replay_performance(perf, rate, recorded)
            count += 1

    # Publish only a complete runtime scenario. Reruns verify the existing snapshot.
    with tempfile.TemporaryDirectory(dir=RESOURCES) as scratch:
        stage = Path(scratch) / "scenario"
        shutil.copytree(src / "policy", stage / "policy")
        shutil.copytree(src / "pool", stage / "pool")
        shutil.copyfile(src / "sim_config.json", stage / "sim_config.json")
        (stage / "policy/pod_policy.json").write_text(
            json.dumps(policy, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        if dest.exists():
            def contents(path):
                return {f.relative_to(path): f.read_bytes() for f in path.rglob("*") if f.is_file()}
            if contents(dest) != contents(stage):
                raise RuntimeError(f"Existing replay scenario differs, inspect before replacing: {dest}")
        else:
            stage.rename(dest)
    print(f"{dest.name}: {count} operations verified")


if __name__ == "__main__":
    for app_name in ("trainticket", "sock-shop"):
        prepare(app_name)
