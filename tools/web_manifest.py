import json
import sys
from pathlib import Path

root = Path(sys.argv[1])
files = sorted(p.relative_to(root).as_posix() for p in (root / "pack").rglob("*") if p.is_file() and p.suffix != ".ogg")
(root / "manifest.json").write_text(json.dumps(files, indent=0) + "\n")
print(f"manifest: {len(files)} files")
