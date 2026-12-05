"""Check the entire Pulse checkpoint independently of protobuf map order."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as directory:
    before, after = (Path(directory) / f"{name}.json" for name in ("before", "after"))
    subprocess.run([*sys.argv[1:], str(before), str(after)], check=True)
    if json.loads(before.read_text()) != json.loads(after.read_text()):
        raise RuntimeError("The rejected solve changed serialized circuit or physiological state")
