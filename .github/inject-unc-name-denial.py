from pathlib import Path

path = Path("core/relinker/io/src/NativePath.cpp")
source = path.read_text(encoding="utf-8")
old = "return GetFinalPathNameByHandleW(handle, output, count, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);"
assert source.count(old) == 1
path.write_text(source.replace(old, "SetLastError(ERROR_ACCESS_DENIED);\n            return DWORD{0};"), encoding="utf-8", newline="\n")