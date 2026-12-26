"""Install the pinned 64-bit SourcePawn compiler from the official Linux archive."""

import hashlib
import json
from pathlib import Path
import shutil
import sys
import tarfile
from tempfile import TemporaryDirectory
from urllib.request import Request, urlopen

LOCK = json.loads(Path(__file__).with_name("sourcepawn-package.lock.json").read_text())
COMPILER = "addons/sourcemod/scripting/spcomp64"


def verified(path):
    if not path.is_file():
        return False
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest() == LOCK["sha256"]


def install(destination):
    destination.mkdir(parents=True, exist_ok=True)
    archive_path = destination / Path(LOCK["url"]).name
    with TemporaryDirectory(dir=destination) as temporary:
        stage = Path(temporary)
        import smx_cache

        def fetch(candidate):
            request = Request(LOCK["url"], headers={"User-Agent": "L4D2-Hibernation-Manager-build"})
            with urlopen(request, timeout=60) as response, candidate.open("wb") as output:
                shutil.copyfileobj(response, output)
            if not verified(candidate):
                raise SystemExit("El paquete de SourcePawn no coincide con el SHA-256 fijado.")

        if smx_cache.enabled():
            archive_path = smx_cache.resolve(archive_path, LOCK["sha256"], fetch)
        elif not verified(archive_path):
            candidate = stage / archive_path.name
            fetch(candidate)
            candidate.replace(archive_path)

        with tarfile.open(archive_path, "r:gz") as archive:
            member = archive.getmember(COMPILER)
            if not member.isfile() or member.size == 0:
                raise SystemExit("El paquete de SourcePawn no contiene spcomp64.")
            compiler = stage / "spcomp64"
            with archive.extractfile(member) as source, compiler.open("wb") as output:
                shutil.copyfileobj(source, output)
            compiler.chmod(0o755)
            compiler.replace(destination / "spcomp64")

    print(f'SourcePawn {LOCK["version"]}: {destination / "spcomp64"}')


if __name__ == "__main__":
    install(Path(sys.argv[1]))
