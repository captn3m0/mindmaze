import json
import sys
from pathlib import Path

root = Path(sys.argv[1])
files = sorted(p.relative_to(root).as_posix() for d in ("pack", "fonts") for p in (root / d).rglob("*") if p.is_file())
(root / "manifest.json").write_text(json.dumps(files, indent=0) + "\n")
print(f"manifest: {len(files)} files")
