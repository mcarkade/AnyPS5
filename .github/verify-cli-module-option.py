from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path.cwd() / "core/relinker/relinker/tests"))
from test_optional_plt import fixture

relinker = Path(sys.argv[1]).resolve()
revision = sys.argv[2]
assert revision in {"before", "after"}

with tempfile.TemporaryDirectory(prefix="module-option-") as directory:
    work = Path(directory)
    source = work / "input.elf"
    source.write_bytes(fixture())
    for name, options, before, after in [
        ("valid", ["--executable-module", "SyntheticMain", "--windows"], (0, b"MZ"), (0, b"MZ")),
        ("valid-dry-run", ["--executable-module", "SyntheticMain", "--dry-run", "--windows"], (0, b""), (0, b"")),
        ("missing-before-windows", ["--executable-module", "--windows"], (0, b"\x7fEL"), (1, b"")),
        ("missing-before-dry-run", ["--executable-module", "--dry-run", "--windows"], (0, b"MZ"), (1, b"")),
    ]:
        output = work / (name + ".exe")
        run = subprocess.run([str(relinker), *options, str(source), str(output)], cwd=work,
                             capture_output=True, text=True, timeout=30)
        magic = output.read_bytes()[:4] if output.exists() else b""
        expected_exit, expected_magic = before if revision == "before" else after
        print(f"{revision} {name}: exit {run.returncode}, output={'absent' if not magic else magic.hex()}", flush=True)
        assert run.returncode == expected_exit and (magic.startswith(expected_magic) if expected_magic else not output.exists()), run.stderr
        if expected_exit:
            assert "--executable-module requires a module name" in run.stderr, run.stderr
