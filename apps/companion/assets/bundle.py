"""Compress the two portraits together for flash."""
from pathlib import Path
import sys
import zlib

output, *inputs = map(Path, sys.argv[1:])
output.write_bytes(zlib.compress(b"".join(path.read_bytes() for path in inputs), level=9))
