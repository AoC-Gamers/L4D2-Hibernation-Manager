"""Stage and validate the Linux x86 SourceMod distribution."""

from argparse import ArgumentParser
import json
from pathlib import Path
from struct import unpack_from
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = json.loads(Path(__file__).with_name("package-map.json").read_text())


def validate_elf(binary):
    if len(binary) < 20 or binary[:6] != b"\x7fELF\x01\x01" or unpack_from("<HH", binary, 16) != (3, 3):
        raise ValueError("The extension must be a little-endian Linux x86 ELF shared object")


def load_files(extension):
    payload = {name: (ROOT / name).read_bytes() for name in MANIFEST["files"]}
    binary = extension.read_bytes()
    validate_elf(binary)
    payload[MANIFEST["extension"]] = binary
    return payload


def stage_files(payload, dist):
    staging = dist / "linux"
    for name, data in payload.items():
        output = staging / name
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_bytes(data)


def validate_archive(payload, archive):
    with ZipFile(archive) as package:
        if sorted(package.namelist()) != sorted(payload):
            raise ValueError("Unexpected files in the release ZIP")
        for name, expected in payload.items():
            if package.read(name) != expected:
                raise ValueError(f"Release ZIP does not match the build: {name}")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "release", "validate"))
    parser.add_argument("extension", type=Path)
    parser.add_argument("dist", type=Path)
    args = parser.parse_args()
    payload = load_files(args.extension)
    if args.action == "stage":
        stage_files(payload, args.dist)
        return

    archive = args.dist / "release" / MANIFEST["archive"]
    if args.action == "release":
        archive.parent.mkdir(parents=True, exist_ok=True)
        with TemporaryDirectory(dir=archive.parent) as directory:
            candidate = Path(directory) / archive.name
            with ZipFile(candidate, "w", ZIP_DEFLATED) as package:
                for name in sorted(payload):
                    package.write(args.dist / "linux" / name, name)
            validate_archive(payload, candidate)
            candidate.replace(archive)
    else:
        validate_archive(payload, archive)
    print(archive)


if __name__ == "__main__":
    main()
