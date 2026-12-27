"""Reject inconsistent release metadata before a tag can be published."""

import argparse
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
# What every YAML on the pages loads. Set it to "v{version}" once the tags are published.
REF = "main"
LOADED = re.compile(r"url: https://github\.com/Juxi98/comfoair-unleashed\n\s+ref: (\S+)")


def loaded_refs():
    """List (place, ref) of each YAML on a page or in an example that loads this project."""
    places = []
    for pattern in ("*.md", "*/*.md", "*/*.yaml"):
        for path in sorted(ROOT.glob(pattern)):
            text = path.read_text()
            for match in LOADED.finditer(text):
                line = text.count("\n", 0, match.end()) + 1
                places.append((f"{path.relative_to(ROOT)}:{line}", match[1]))
    return places


def check_release(version):
    """Validate a stable version and every user-visible copy of that version."""
    if not re.fullmatch(r"(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)", version):
        raise ValueError("Use a stable version such as 1.0.0, without the v prefix")
    if (ROOT / "VERSION").read_text().strip() != version:
        raise ValueError("Requested version must match VERSION")
    places, ref = loaded_refs(), REF.format(version=version)
    if wrong := [place for place, loaded in places if loaded != ref]:
        raise ValueError(f"Write ref: {ref} in {', '.join(wrong)}")
    if not any(place.startswith("README.md:") for place, _ in places):
        raise ValueError("README.md must show how to load the project")
    header = (ROOT / "components/comfoair/comfoair.h").read_text()
    if f'COMFOAIR_COMPONENT_VERSION[] = "{version}";' not in header:
        raise ValueError("Update the component version in comfoair.h")
    if f"## [Unleashed {version}]\n" not in (ROOT / "CHANGELOG.md").read_text():
        raise ValueError("Add this version to CHANGELOG.md")
    notes = (ROOT / "RELEASE_NOTES.md").read_text()
    if not notes.startswith(f"# ComfoAir Unleashed {version}\n"):
        raise ValueError("Update RELEASE_NOTES.md for this version")
    return f"v{version}"


def main():
    """Print the checked tag or exit unsuccessfully with an actionable message."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version", nargs="?")
    arguments = parser.parse_args()
    try:
        version = (ROOT / "VERSION").read_text().strip()
        print(check_release(arguments.version if arguments.version is not None else version))
    except ValueError as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
