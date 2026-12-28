"""Generate/check the cross-profile option inventory using the actual ESPHome schemas."""
import argparse
import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "doc/integration-options.md"


def entities(profile, path):
    spec = importlib.util.spec_from_file_location(profile, path / "components/comfoair/__init__.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    base = {key: kind for kind, keys in module.helper_comfoair.items() for key in keys}
    base.update({key: kind for kind, keys in getattr(module, "ACCESSORIES", {}).items() for key in keys})
    base.update({key: "button" for key in getattr(module, "KEY_BUTTONS", {})})
    return base


def gate(key, kind):
    if key in {"frame_catalogue", "frame_log", "changed_frame", "read_all_data", "rf_telegram", "rf_address", "rf_device_id"}:
        return "Raw diagnostics opt-in; read-all actively polls"
    if kind in {"sensor", "binary_sensor", "text_sensor"}:
        return "Observation; model evidence required"
    if key == "comfort_temperature_number":
        return "Basic write opt-in (12–29 °C)"
    return "Full write behavior in fake UART only"


def inventory():
    stable = entities("stable_driver", ROOT)
    lab = entities("unleashed_profile", ROOT / "profiles/unleashed")
    experimental = {"heat_recovery_efficiency", "supply_air_efficiency"} & stable.keys()
    lines = [
        "# Integration option inventory",
        "",
        "Generated from the two component registrations. This records names and policy, **not** device support or identical semantics.",
        "The climate entity and its level/temperature controls are separate from these optional entities.",
        "See the [device and release gates](integration-unleashed.md) and the [fork option reference](../profiles/unleashed/doc/entities.md).",
        "",
        f"- Main driver on this branch: {len(stable)} optional entity keys, "
        f"including {len(experimental)} experimental temperature-ratio candidates.",
        f"- Imported profile: {len(lab)} optional entity keys; {len(set(stable) & set(lab))} names shared.",
        "",
        "| YAML entity key | Main driver on this branch | Imported profile | Imported profile gate |",
        "| --- | --- | --- | --- |",
    ]
    for key in sorted(stable.keys() | lab.keys()):
        main_kind = stable.get(key, "—")
        if key in experimental:
            main_kind += " (experimental only)"
        lines.append(f"| `{key}` | {main_kind} | {lab.get(key, '—')} | "
                     f"{gate(key, lab[key]) if key in lab else '—'} |")
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    text = inventory()
    if args.check:
        if not OUTPUT.is_file() or OUTPUT.read_text() != text:
            raise SystemExit("Inventory outdated. Run python tools/integration_inventory.py")
    else:
        OUTPUT.write_text(text)
