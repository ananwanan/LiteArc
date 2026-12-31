"""Small reproducible fixture for entry_open_native_test and desktop checks."""
import argparse
import io
from pathlib import Path
import zipfile

parser = argparse.ArgumentParser()
parser.add_argument("output", type=Path)
args = parser.parse_args()
args.output.parent.mkdir(parents=True, exist_ok=True)
inner = io.BytesIO()
with zipfile.ZipFile(inner, "w", zipfile.ZIP_DEFLATED) as archive:
    archive.writestr("inside.txt", "LiteArc nested archive test.\n")
with zipfile.ZipFile(args.output, "w", zipfile.ZIP_DEFLATED) as archive:
    archive.writestr("folder/内部.dat", inner.getvalue())
    archive.writestr("folder/说明.txt", "LiteArc default application test.\n")
    archive.writestr("small.bin", bytes(1536))
    archive.writestr("medium.bin", bytes(2 * 1024 * 1024))
