import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
STARTERS = ROOT / "cli-starters"
CONTRACT = ROOT / "tests" / "cli-contract.json"
ENVELOPE = b'{"protocol":1,"kind":"error"'
# combined Build rewrites this literal; the test proves it tracks package.json.
VERSION_ENVELOPE = '{"protocol":1,"version":"21.0.1"}'
sys.path.insert(0, str(ROOT / "scripts"))
import build_cli


def execute(executable, arguments, timeout=30):
    return subprocess.run([os.fspath(executable), *arguments],
                          capture_output=True, timeout=timeout)


class ContractTests:
    @classmethod
    def setUpClass(cls):
        selected = os.environ.get("TEST_CLI_LANGUAGE")
        if selected not in (None, "none", "go", "rust", "cpp"):
            raise RuntimeError("TEST_CLI_LANGUAGE must be none, go, rust, or cpp")
        if selected == "none":
            raise unittest.SkipTest("CLI toolchains disabled by TEST_CLI_LANGUAGE=none")
        if selected is not None and selected != cls.language:
            raise unittest.SkipTest("TEST_CLI_LANGUAGE selects " + selected)

        config_path = ROOT / "template.json"
        config = json.loads(config_path.read_text(encoding="utf-8")) if config_path.exists() else {}
        initialized = config.get("initialized", False) or (ROOT / "cli").is_dir()
        if initialized:
            configured = config.get("language")
            if configured not in ("go", "rust", "cpp"):
                raise RuntimeError("initialized template.json must configure a CLI language")
            if configured != cls.language:
                if selected is not None:
                    raise RuntimeError(
                        "TEST_CLI_LANGUAGE selects " + selected
                        + " but template.json configures " + configured
                    )
                raise unittest.SkipTest("initialized template selects " + configured)
            original = ROOT / "cli"
            executable_name = config["cli"]
        else:
            original = STARTERS / cls.language
            executable_name = "component-cli"
        if not original.is_dir():
            raise RuntimeError("missing CLI source directory: " + str(original))

        def unavailable(message):
            if selected is not None:
                raise RuntimeError("selected " + cls.language + " toolchain unavailable: " + message)
            raise unittest.SkipTest("unavailable toolchain: " + message)

        missing = [tool for tool in cls.tools if shutil.which(tool) is None]
        if missing:
            unavailable(", ".join(missing))
        compiler = None
        if cls.language == "cpp" and os.name != "nt":
            compiler = next(
                (shutil.which(tool) for tool in ("c++", "g++", "clang++") if shutil.which(tool)),
                None,
            )
            if compiler is None:
                unavailable("C++17 compiler")
        scratch = tempfile.TemporaryDirectory(prefix=".cli-test path ", dir=Path(__file__).parent)
        cls.addClassCleanup(scratch.cleanup)
        root = Path(scratch.name)
        source = root / "source"
        shutil.copytree(original, source)
        # The CLI project includes repository-level cmake/ modules and the
        # vendored single-header libraries next to it.
        for name in ("cmake", "third_party"):
            sibling = original.parent / name
            if not sibling.is_dir():
                continue
            if name == "third_party":
                # Only the vendored headers; the sherpa-onnx checkout is huge.
                (source.parent / name).mkdir()
                for entry in sibling.iterdir():
                    if entry.name == "sherpa-onnx":
                        continue
                    target = source.parent / name / entry.name
                    if entry.is_dir():
                        shutil.copytree(entry, target)
                    else:
                        shutil.copy2(entry, target)
            else:
                shutil.copytree(sibling, source.parent / name)
        environment = os.environ.copy()
        executable_name += ".exe" if os.name == "nt" else ""
        execution_directory = root / "executables with spaces"
        execution_directory.mkdir()
        cls.executable = execution_directory / executable_name
        if cls.language == "go":
            environment.pop("GOOS", None)
            environment.pop("GOARCH", None)
            environment["CGO_ENABLED"] = "0"
            environment.update(
                GOCACHE=str(root / "go-cache"),
                GOPATH=str(root / "go-path"),
                GOTOOLCHAIN="local",
                GOPROXY="off",
                GOSUMDB="off",
            )
            commands = [["go", "build", "-o", str(cls.executable), "."]]
        elif cls.language == "rust":
            environment.pop("CARGO_BUILD_TARGET", None)
            environment["CARGO_TARGET_DIR"] = str(root / "target")
            built_executable = root / "target" / "release" / executable_name
            commands = [["cargo", "build", "--release", "--locked"]]
        else:
            build = root / "build"
            built_executable = build / executable_name
            sherpa = ROOT / "third_party" / "sherpa-onnx"
            commands = [
                ["cmake", "-S", str(source), "-B", str(build),
                 "-DCMAKE_BUILD_TYPE=Release",
                 *(["-DSHERPA_ONNX_SOURCE_DIR=" + str(sherpa)] if sherpa.is_dir() else []),
                 *([] if os.name == "nt" else ["-DCMAKE_CXX_COMPILER=" + compiler]),
                 *(["-A", "x64"] if os.name == "nt" else [])],
                ["cmake", "--build", str(build), "--config", "Release"],
            ]
        # A cold release build of the whole static dependency tree needs well over
        # fifteen minutes on an Intel macOS runner, so the budget is configurable.
        budget = int(os.environ.get("CLI_BUILD_TIMEOUT", "3600"))
        for command in commands:
            result = subprocess.run(
                command, cwd=source, env=environment, capture_output=True, timeout=budget
            )
            if result.returncode:
                raise RuntimeError(
                    "build failed: " + repr(command) + "\n"
                    + result.stdout.decode("utf-8", errors="replace")
                    + result.stderr.decode("utf-8", errors="replace")
                )
        if cls.language == "cpp" and not built_executable.exists():
            built_executable = build / "Release" / executable_name
        if cls.language != "go":
            shutil.copy2(built_executable, cls.executable)

    def test_contract_vectors(self):
        version = json.loads((ROOT / "package.json").read_text(encoding="utf-8"))["version"]
        build_cli.smoke_test(self.executable, version, CONTRACT)

    def test_version_envelope_tracks_component_version(self):
        version = json.loads((ROOT / "package.json").read_text(encoding="utf-8"))["version"]
        self.assertEqual(json.loads(VERSION_ENVELOPE), {"protocol": 1, "version": version})

    def test_json_version_reports_component_version(self):
        version = json.loads((ROOT / "package.json").read_text(encoding="utf-8"))["version"]
        result = execute(self.executable, ["--version", "--json"])
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stderr, b"")
        payload = json.loads(result.stdout.decode("utf-8"))
        self.assertEqual(payload["protocol"], 1)
        self.assertEqual(payload["version"], version)
        self.assertEqual(payload["name"], "moonshine-cli")

    def test_executable_path_carries_spaces(self):
        self.assertIn(" ", os.fspath(self.executable))

    def test_rejected_arguments_use_the_protocol_envelope(self):
        for arguments in ([], [""], ["nonsense-command"], ["transcribe"],
                          ["transcribe", "--input"], ["--nope", "extra"]):
            with self.subTest(arguments=arguments):
                result = execute(self.executable, arguments)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, b"")
                self.assertTrue(result.stderr.startswith(ENVELOPE),
                                result.stderr.decode("utf-8", errors="replace"))
                result.stderr.decode("utf-8")

    @unittest.skipUnless(os.name == "posix", "raw byte arguments require POSIX")
    def test_malformed_utf8_arguments_are_rejected_safely(self):
        malformed = [
            b"\x80", b"\xff", b"\xc0\xaf", b"\xc1\xbf", b"\xc2",
            b"\xe2\x82", b"\xe2(\xa1", b"\xe0\x80\x80", b"\xed\xa0\x80",
            b"\xf0\x80\x80\x80", b"\xf4\x90\x80\x80", b"\xf5\x80\x80\x80",
            b"\xf8\x88\x80\x80\x80", b"valid\xfe",
        ]
        for value in malformed:
            with self.subTest(value=value):
                result = subprocess.run([os.fspath(self.executable), value],
                                        capture_output=True, timeout=30)
                self.assertNotEqual(result.returncode, 0)
                result.stderr.decode("utf-8")
                self.assertTrue(result.stderr.startswith(ENVELOPE))


class GoCLI(ContractTests, unittest.TestCase):
    language = "go"
    tools = ("go",)


class RustCLI(ContractTests, unittest.TestCase):
    language = "rust"
    tools = ("cargo", "rustc")


class CppCLI(ContractTests, unittest.TestCase):
    language = "cpp"
    tools = ("cmake",)


if __name__ == "__main__":
    unittest.main()
