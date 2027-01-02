import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[4]
CMAKE = shutil.which("cmake")


class JpegToolchainFixture(unittest.TestCase):
    def build(self, configured=False, launcher=False, incremental=False):
        self.assertIsNotNone(CMAKE, "CMake is required for the external-project fixture")
        with tempfile.TemporaryDirectory(prefix="jpeg toolchain ") as directory:
            root = pathlib.Path(directory)
            source = root / "source"
            jpeg = source / "3rdparty/libjpeg-turbo"
            (jpeg / "src").mkdir(parents=True)
            (source / "3rdparty/stb").mkdir()
            probe = "int jpeg_toolchain_probe(void) { return 123; }\n"
            if configured:
                probe = "#if !defined(ANYPS5_JPEG_TOOLCHAIN_PROBE) || ANYPS5_JPEG_TOOLCHAIN_PROBE != 123\n#error nested JPEG build lost the selected toolchain\n#endif\n" + probe
            (jpeg / "probe.c").write_text(probe)
            if launcher:
                (jpeg / "probe.cpp").write_text("int jpeg_launcher_probe() { return 0; }\n")
            languages = "C CXX" if launcher else "C"
            sources = "probe.c probe.cpp" if launcher else "probe.c"
            (jpeg / "CMakeLists.txt").write_text(f"""cmake_minimum_required(VERSION 3.20)
project(JpegToolchainChild LANGUAGES {languages})
add_library(turbojpeg STATIC {sources})
if(MSVC)
    set_target_properties(turbojpeg PROPERTIES OUTPUT_NAME turbojpeg-static)
endif()
install(TARGETS turbojpeg ARCHIVE DESTINATION lib)
""")
            (source / "consumer.c").write_text(
                "#include <stdio.h>\nint jpeg_toolchain_probe(void);\n"
                'int main(void) { printf("%d", jpeg_toolchain_probe()); return 0; }\n'
            )
            helper = (ROOT / "core/Decoder/Jpeg/CMakeLists.txt").as_posix()
            (source / "CMakeLists.txt").write_text(f"""cmake_minimum_required(VERSION 3.20)
project(JpegToolchainParent LANGUAGES C CXX)
set(BUILD_TESTING OFF)
add_library(probe_runtime INTERFACE)
include([==[{helper}]==])
add_jpeg_decoder(probe_decoder probe_runtime)
add_executable(consumer consumer.c)
target_link_libraries(consumer PRIVATE jpeg_turbo)
file(GENERATE OUTPUT "consumer-$<CONFIG>.txt" CONTENT "$<TARGET_FILE:consumer>")
""")
            command = [CMAKE, "-S", str(source), "-B", str(root / "build"), "-DCMAKE_BUILD_TYPE=Release"]
            if configured:
                toolchain = root / "selected toolchain.cmake"
                toolchain.write_text('set(CMAKE_C_FLAGS_INIT "${CMAKE_C_FLAGS_INIT} -DANYPS5_JPEG_TOOLCHAIN_PROBE=123")\n')
                command.append("-DCMAKE_TOOLCHAIN_FILE=" + str(toolchain))
            if launcher:
                wrapper = root / "compiler launcher.py"
                wrapper.write_text(
                    "from pathlib import Path\n"
                    "import subprocess, sys\n"
                    "if sys.argv[1] != 'profile with spaces':\n"
                    "    raise SystemExit('compiler launcher lost its argument')\n"
                    "subprocess.run(sys.argv[3:], check=True)\n"
                    "Path(sys.argv[2]).touch()\n",
                    encoding="utf-8",
                )
                command.extend(("-G", "Ninja"))
                for language in ("C", "CXX"):
                    marker = root / f"{language} marker"
                    arguments = ";".join((pathlib.Path(sys.executable).as_posix(), wrapper.as_posix(),
                                          "profile with spaces", marker.as_posix()))
                    command.append(f"-DCMAKE_{language}_COMPILER_LAUNCHER={arguments}")
            self.run_command(command)
            target = "consumer" if incremental else "jpeg_turbo_external"
            build = [CMAKE, "--build", str(root / "build"), "--target", target, "--parallel", "1", "--config", "Release"]
            self.run_command(build)
            if incremental:
                consumer = (root / "build/consumer-Release.txt").read_text()
                self.assertEqual(self.run_command([consumer]), "123")
                (jpeg / "probe.c").write_text("int jpeg_toolchain_probe(void) { return 456; }\n")
                self.run_command(build)
                self.assertEqual(self.run_command([consumer]), "456")
                linked = pathlib.Path(consumer).stat().st_mtime_ns
                for installed in (root / "build/libjpeg-turbo/lib").glob("*turbojpeg*"):
                    installed.touch()
                self.run_command(build)
                self.assertEqual(pathlib.Path(consumer).stat().st_mtime_ns, linked,
                                 "rewriting the installed archive, as ranlib does on macOS, relinked the consumer")
            archives = list((root / "build/libjpeg-turbo/lib").glob("*turbojpeg*"))
            self.assertTrue(archives)
            self.assertTrue(all(path.stat().st_size > 0 for path in archives))
            if launcher:
                self.assertTrue((root / "C marker").is_file())
                self.assertTrue((root / "CXX marker").is_file())

    def run_command(self, command):
        result = subprocess.run(command, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.assertEqual(result.returncode, 0, " ".join(command) + "\n" + result.stdout[-7000:])
        return result.stdout


class JpegToolchain(JpegToolchainFixture):
    def test_selected_toolchain_reaches_nested_compilation(self):
        self.build(True)

    def test_native_build_relinks_after_nested_source_changes(self):
        self.build(incremental=True)


class JpegCompilerLauncher(JpegToolchainFixture):
    @unittest.skipUnless(shutil.which("ninja"), "Ninja is required for compiler launchers")
    def test_compiler_launcher_arguments_reach_nested_compilation(self):
        self.build(launcher=True)


if __name__ == "__main__":
    unittest.main()
