"""Generate tiny GNU/POSIX TARs and adjacent originals for entry-open regression."""
import argparse
from pathlib import Path
import tarfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    target = parser.parse_args().directory
    target.mkdir(parents=True, exist_ok=True)
    for name in ("first.txt", "second.txt"):
        (target / name).write_text(f"LiteArc TAR entry: {name}\n", encoding="utf-8")
    for name, format in (("gnu.tar", tarfile.GNU_FORMAT), ("posix.tar", tarfile.USTAR_FORMAT)):
        with tarfile.open(target / name, "w", format=format) as archive:
            for source in ("first.txt", "second.txt"):
                archive.add(target / source, arcname=source)


if __name__ == "__main__":
    main()
