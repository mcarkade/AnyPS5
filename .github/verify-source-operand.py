import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_compile

with TemporaryDirectory() as scratch:
    root = Path(scratch).resolve()
    for name in ("build", "src", "overlay"):
        (root / name).mkdir()
    build = root / "build"
    target = root / "src" / "unit.c"
    alias = root / "overlay" / "unit.c"
    target.write_text('#include "local.h"\nint value = LOCAL;\n')
    alias.symlink_to(target)
    (alias.parent / "local.h").write_text("#define LOCAL 1\n")
    subprocess.run(["git", "init", "-q", str(root)], check=True)
    compiler = shutil.which("gcc")
    assert compiler and "winlibs" in compiler.lower(), compiler
    for operand in (str(alias), os.path.relpath(alias, build)):
        arguments = [compiler, "-c", operand, "-o", "unit.o"]
        expected = [compiler, "-fsyntax-only", operand]
        (build / "compile_commands.json").write_text(json.dumps([
            {"directory": str(build), "file": str(alias), "arguments": arguments}
        ]))
        saved_source = check_compile.resolve_source(alias, root)[0]
        actual = check_compile.syntax_arguments(arguments, build, saved_source)
        print(f"{alias=} {saved_source=} {expected=} {actual=}")
        for label, command in (("direct", expected), ("rewritten", actual)):
            result = subprocess.run(command, cwd=build, text=True, capture_output=True)
            print(f"{label}: {result.returncode}\n{result.stderr}")
        checked = subprocess.run([sys.executable, "-I", str(Path(check_compile.__file__)),
                                  "overlay/unit.c"], cwd=root, text=True, capture_output=True)
        print(f"CLI: {checked.returncode}\n{checked.stdout}\n{checked.stderr}")

