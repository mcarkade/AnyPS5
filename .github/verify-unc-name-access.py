import json
from pathlib import Path
import subprocess
import sys

mode, root, unc = sys.argv[1:4]
root, unc = Path(root), Path(unc)
sys.path.insert(0, str(Path.cwd() / "core/relinker/relinker/tests"))
from test_guest_intel_trampolines import main_fixture

fixture = root / "restricted" / "fixture"
if mode == "prepare":
    (fixture / "sce_module").mkdir(parents=True)
    (fixture / "custom").mkdir()
    (fixture / "title.bin").write_bytes(main_fixture())
    (root / "restricted" / "out").mkdir()
    (root / "drive-out").mkdir()
    sys.exit(0)

cli = Path(sys.argv[4])
name = Path("restricted") / "out" / f"{mode}.exe"
share_input = unc / "restricted" / "fixture" / "title.bin"
output = root / name
cases = [
    ("single-export", ["--skip-sce-module", str(fixture / "title.bin"), str(unc / name)]),
    ("automatic-module-scan", ["--dry-run-json", str(share_input), str(root / "drive-out" / f"{mode}.exe")]),
    ("custom-module-check", ["--dry-run-json", "--module-dir", "custom", str(share_input),
                             str(root / "drive-out" / f"{mode}-custom.exe")]),
]
for label, args in cases:
    result = subprocess.run([str(cli), "--windows", *args], capture_output=True, timeout=60)
    message = result.stderr.decode("utf-8", "replace")
    print(json.dumps({"mode": mode, "case": label, "exit": result.returncode, "stderr": message}), flush=True)
    if mode.startswith("acl-"):
        if label == "single-export" and result.returncode == 0:
            assert output.read_bytes().startswith(b"MZ"), output
        continue
    if mode == "fault-old" or label == "custom-module-check":
        assert result.returncode == 2 and "Cannot canonicalize path" in message, (label, message)
        assert not output.exists() or label != "single-export"
        continue
    assert result.returncode == 0, (label, result.stdout, message)
    if label == "single-export":
        assert output.read_bytes().startswith(b"MZ"), output
    else:
        plan = json.loads(result.stdout)
        assert plan["convertedExecutables"] == 1 and plan["convertedModules"] == 0, plan
print(f"{mode} validated", flush=True)