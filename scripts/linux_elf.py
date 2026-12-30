# SPDX-License-Identifier: EUPL-1.2
"""Copy the DT_NEEDED closure of a set of amd64 executables, without running them."""
from pathlib import Path
import re
import shutil
import subprocess


def dependencies(lib, entries):
    lib.mkdir(parents=True, exist_ok=True)
    queue = list(entries)
    for path in queue:
        dynamic = subprocess.check_output(["readelf", "-dW", path], text=True)
        for name in re.findall(r"\(NEEDED\).*?\[([^]/]+)\]", dynamic):
            if (lib / name).exists():
                continue
            shutil.copy(Path("/usr/lib/x86_64-linux-gnu") / name, lib / name)
            queue.append(lib / name)
    return len(queue)
