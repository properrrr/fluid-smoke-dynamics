"""Create a drag-and-drop release from the bundled ASIs or a local build."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import argparse

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--plugins", type=Path, default=root / "package/files")
args = parser.parse_args()
package = root / "package"
files = {
    "README.txt": package / "README.txt",
    "plugins/Fluid Smoke Dynamics Menu.asi": args.plugins / "Fluid Smoke Dynamics Menu.asi",
    "plugins/Fluid Smoke Dynamics.asi": args.plugins / "Fluid Smoke Dynamics.asi",
    "plugins/SmokeMenu.ini": root / "menu/SmokeMenu.ini",
    "plugins/Fluid Smoke Dynamics.ini": package / "recommended/Fluid Smoke Dynamics.ini",
}
payload = {name: path.read_bytes() for name, path in files.items()}
archive = Path("Fluid-Smoke-Dynamics-v4.1.14-proper.1-Full.zip")
with ZipFile(archive, "x", ZIP_DEFLATED) as output:
    for name, data in payload.items():
        output.writestr(name, data)
digest = sha256(archive.read_bytes()).hexdigest()
archive.with_suffix(".zip.sha256").write_text(f"{digest}  {archive.name}\n", encoding="ascii")
print(archive, digest)
