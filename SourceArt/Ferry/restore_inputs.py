"""Verify the original inputs locally. Add --download to restore missing free files."""

import argparse
import hashlib
import json
from pathlib import Path
import sys
from urllib.error import URLError
from urllib.request import Request, urlopen


ROOT = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--download", action="store_true", help="fetch missing files listed in sources.json")
    args = parser.parse_args()
    manifest = json.loads((ROOT / "sources.json").read_text())
    problems = []
    for name, source in manifest.items():
        target = (ROOT / name).resolve()
        if ROOT not in target.parents or not source["url"].startswith("https://"):
            raise ValueError(name)
        try:
            if target.exists():
                data = target.read_bytes()
            elif args.download:
                print("Fetching", name, flush=True)
                req = Request(source["url"], headers={"User-Agent": "LowFerry-art/1.0 (manual asset restore)"})
                with urlopen(req, timeout=90) as response:
                    data = response.read(40 * 1024 * 1024)
            else:
                problems.append(f"Missing {name}")
                continue
            if hashlib.sha256(data).hexdigest() != source["sha256"]:
                problems.append(f"Different file at {name}. Check against the original offline kit.")
                continue
            if not target.exists():
                target.parent.mkdir(parents=True, exist_ok=True)
                with target.open("xb") as fp:
                    fp.write(data)
        except (OSError, URLError) as exc:
            problems.append(f"{name} could not be read. {exc}")
    if problems:
        print(*problems, sep="\n", file=sys.stderr)
        return 1
    print(f"Verified {len(manifest)} inputs and license files.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
