import hashlib
import json
from pathlib import Path
import subprocess
import sys

drive_root = Path(sys.argv[1])
unc_root = Path(sys.argv[2])
relinker = Path(sys.argv[3])
revision = sys.argv[4]
sys.path.insert(0, str(Path.cwd() / "core/relinker/relinker/tests"))
from test_guest_intel_trampolines import main_fixture
from test_guest_module_directories import module_with_symbol

fixture = drive_root / "fixture"
module_dir = fixture / "sce_module"
module_dir.mkdir(parents=True, exist_ok=True)
(fixture / "picker").mkdir(exist_ok=True)
(fixture / "title.bin").write_bytes(main_fixture())
(fixture / "picker/second.bin").write_bytes(main_fixture())
(module_dir / "bundled.prx").write_bytes(module_with_symbol(True))
unc_fixture = unc_root / fixture.name
extended_root = Path("\\\\?\\unc\\" + str(unc_root)[2:])
extended_fixture = extended_root / fixture.name
extra = ["--executable", "picker/second.bin", "--registry"]
matrix = [
    ("unc-both", unc_fixture, unc_root, [], False, True),
    ("unc-input", unc_fixture, drive_root, [], False, True),
    ("unc-output", fixture, unc_root, [], False, True),
    ("unc-explicit-root", fixture, drive_root, ["--sce-module-path", str(unc_fixture)], False, True),
    ("unc-extra-executable", unc_fixture, unc_root, extra, True, True),
    ("extended-unc", extended_fixture, extended_root, extra, True, True),
    ("drive-both", fixture, drive_root, [], False, False),
    ("drive-extra-executable", fixture, drive_root, extra, True, False),
]

def run(source, output, options):
    command = [str(relinker), "--windows", *options, str(source), str(output)]
    return subprocess.run(command, capture_output=True, timeout=60)

def manifest(directory):
    return {
        p.relative_to(directory).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
        for p in sorted(directory.rglob("*")) if p.is_file()
    }

results = {}
for name, source, output, options, has_extra, uses_unc in matrix:
    relative = Path(revision) / name
    local = drive_root / relative
    local.mkdir(parents=True, exist_ok=True)
    run_result = run(source / "title.bin", output / relative / "app.exe", options)
    files = manifest(local)
    error = run_result.stderr.decode("utf-8", "replace")
    print(json.dumps({"case": name, "exit": run_result.returncode, "files": files, "stderr": error}), flush=True)
    if uses_unc and revision == "main":
        assert not files, (name, files)
        if name == "unc-output":
            assert run_result.returncode == 0, (name, error)
            misplaced = Path(Path.cwd().anchor) / str(output).lstrip("\\") / relative
            assert (misplaced / "app.exe").read_bytes().startswith(b"MZ"), misplaced
            print(f"{name}: returned success but wrote the executable to {misplaced}", flush=True)
        else:
            assert run_result.returncode == 2, (name, error)
        continue
    assert run_result.returncode == 0
    assert (local / "app.exe").read_bytes().startswith(b"MZ")
    assert (local / "app0/sce_module/bundled.prx.guest.prx").read_bytes().startswith(b"MZ")
    if has_extra:
        assert (local / "picker.second.bin.exe").read_bytes().startswith(b"MZ")
        assert {
            "app.registry.json",
            "app.bundled.prx.guest.prx.registry.json",
            "picker.second.bin.registry.json",
        } <= files.keys()
    results[name] = files

    repeated = run(source / "title.bin", output / relative / "app.exe", options)
    assert repeated.returncode == 0, (name, repeated.stderr)
    assert manifest(local) == files, name
    print(f"{name}: existing output re-export produced identical files", flush=True)

if revision == "main":
    (drive_root / "baseline.json").write_text(json.dumps(results), encoding="utf-8")
else:
    baseline = json.loads((drive_root / "baseline.json").read_text(encoding="utf-8"))
    for name, _, _, _, has_extra, _ in matrix:
        control = "drive-extra-executable" if has_extra else "drive-both"
        assert results[name] == baseline[control], name
    print("Every conversion matches its exact main drive-letter control", flush=True)
