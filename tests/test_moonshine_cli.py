#!/usr/bin/env python3
"""Integration tests for the Moonshine CLI.

These run the real executable against a real model. They skip when the
executable or the pinned model store is unavailable, so the suite stays usable
in a checkout without model weights.

    python3 scripts/fetch_model.py --model moonshine-v2-tiny-en --output models
    MOONSHINE_CLI=build/cli/moonshine-cli python3 -m unittest tests.test_moonshine_cli -v
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CLI = Path(os.environ.get("MOONSHINE_CLI", ROOT / "build" / "cli" / "moonshine-cli"))
MODELS = Path(os.environ.get("MOONSHINE_MODELS", ROOT / "models"))
MODEL = MODELS / "moonshine-v2-tiny-en"
SAMPLE = MODEL / "test-0.wav"

EXPECTED_TEXT = ("Ask not what your country can do for you. "
                 "Ask what you can do for your country.")

AVAILABLE = CLI.is_file() and MODEL.is_dir() and SAMPLE.is_file()
SKIP_REASON = f"missing CLI ({CLI}) or model ({MODEL}); run scripts/fetch_model.py"


def run(*arguments: str, stdin: str | None = None) -> subprocess.CompletedProcess:
    return subprocess.run(
        [str(CLI), *arguments],
        input=stdin,
        capture_output=True,
        text=True,
        encoding="utf-8",
        timeout=180,
        check=False,
    )


def events(stdout: str) -> list[dict]:
    return [json.loads(line) for line in stdout.splitlines() if line.strip()]


def error_of(process: subprocess.CompletedProcess) -> dict:
    payload = json.loads(process.stderr.strip().splitlines()[-1])
    return payload["error"]


@unittest.skipUnless(AVAILABLE, SKIP_REASON)
class VersionContract(unittest.TestCase):
    def test_version_text(self):
        process = run("--version")
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertIn("moonshine-cli 1.0.0", process.stdout)
        self.assertIn("protocol 1", process.stdout)

    def test_version_json(self):
        process = run("--version", "--json")
        self.assertEqual(process.returncode, 0, process.stderr)
        payload = json.loads(process.stdout)
        self.assertEqual(payload["protocol"], 1)
        self.assertEqual(payload["version"], "1.0.0")
        self.assertEqual(payload["engine"], "sherpa-onnx")

    def test_help_lists_commands(self):
        process = run("--help")
        self.assertEqual(process.returncode, 0)
        for command in ("transcribe", "serve", "check", "models", "devices", "doctor"):
            self.assertIn(command, process.stdout)


@unittest.skipUnless(AVAILABLE, SKIP_REASON)
class ModelCommands(unittest.TestCase):
    def test_validate(self):
        process = run("models", "validate", "--model", str(MODEL))
        self.assertEqual(process.returncode, 0, process.stderr)
        payload = json.loads(process.stdout)
        self.assertTrue(payload["valid"])
        self.assertTrue(payload["verified"])
        self.assertEqual(payload["architecture"], "moonshine-v2")

    def test_info_reports_manifest_fields(self):
        process = run("models", "info", "--model", str(MODEL))
        self.assertEqual(process.returncode, 0, process.stderr)
        payload = json.loads(process.stdout)
        self.assertEqual(payload["engine"], "sherpa-onnx")
        self.assertEqual(payload["sampleRate"], 16000)
        self.assertEqual(payload["files"]["encoder"], "encoder_model.ort")
        self.assertFalse(payload["capabilities"]["wordTimestamps"])
        self.assertFalse(payload["capabilities"]["partialResults"])

    def test_check_loads_model(self):
        process = run("check", "--model", str(MODEL))
        self.assertEqual(process.returncode, 0, process.stderr)
        payload = json.loads(process.stdout)
        self.assertTrue(payload["loadable"])
        self.assertTrue(payload["verified"])

    def test_registry_list(self):
        process = run("models", "list", "--registry",
                      str(MODELS / "registry.json"), "--json")
        self.assertEqual(process.returncode, 0, process.stderr)
        payload = json.loads(process.stdout)
        identifiers = [entry["id"] for entry in payload["models"]]
        self.assertIn("moonshine-v2-tiny-en", identifiers)

    def test_missing_model_is_exit_3(self):
        process = run("check", "--model", str(MODELS / "does-not-exist"))
        self.assertEqual(process.returncode, 3)
        error = error_of(process)
        self.assertEqual(error["code"], "model_missing")
        self.assertIn("does-not-exist", error["message"] + error.get("details", ""))

    def test_checksum_mismatch_is_exit_3(self):
        with tempfile.TemporaryDirectory() as temporary:
            copy = Path(temporary) / "model"
            copy.mkdir()
            for name in ("tokens.txt", "encoder_model.ort",
                         "decoder_model_merged.ort", "model.json"):
                shutil.copy(MODEL / name, copy / name)
            data = (copy / "tokens.txt").read_bytes()
            (copy / "tokens.txt").write_bytes(data[:-100])
            process = run("models", "validate", "--model", str(copy))
            self.assertEqual(process.returncode, 3)
            self.assertEqual(error_of(process)["code"], "model_checksum_failed")

    def test_v1_layout_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            copy = Path(temporary) / "model"
            copy.mkdir()
            for name in ("tokens.txt", "encoder_model.ort",
                         "decoder_model_merged.ort"):
                shutil.copy(MODEL / name, copy / name)
            manifest = json.loads((MODEL / "model.json").read_text(encoding="utf-8"))
            manifest["files"] = {
                "encoder": {"path": "encoder_model.ort"},
                "preprocessor": {"path": "encoder_model.ort"},
                "uncached_decoder": {"path": "decoder_model_merged.ort"},
                "cached_decoder": {"path": "decoder_model_merged.ort"},
                "tokens": {"path": "tokens.txt"},
            }
            (copy / "model.json").write_text(json.dumps(manifest), encoding="utf-8")
            process = run("models", "validate", "--model", str(copy))
            self.assertEqual(process.returncode, 3)
            error = error_of(process)
            self.assertEqual(error["code"], "model_incompatible")
            self.assertIn("v1", error["message"])


@unittest.skipUnless(AVAILABLE, SKIP_REASON)
class Transcribe(unittest.TestCase):
    def test_text_format(self):
        process = run("transcribe", "--model", str(MODEL), "--input", str(SAMPLE),
                      "--format", "text")
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(process.stdout.strip(), EXPECTED_TEXT)

    def test_jsonl_event_sequence(self):
        process = run("transcribe", "--model", str(MODEL), "--input", str(SAMPLE))
        self.assertEqual(process.returncode, 0, process.stderr)
        parsed = events(process.stdout)
        kinds = [event["kind"] for event in parsed]
        self.assertEqual(kinds[0], "ready")
        self.assertEqual(kinds[-1], "stopped")
        self.assertIn("final", kinds)
        self.assertEqual([event["seq"] for event in parsed],
                         list(range(1, len(parsed) + 1)))
        for event in parsed:
            self.assertEqual(event["protocol"], 1)
            self.assertEqual(event["version"], "1.0.0")
            self.assertEqual(event["engine"], "sherpa-onnx")
            self.assertIn("session", event)
            self.assertIn("timestamp", event)
        final = next(event for event in parsed if event["kind"] == "final")
        self.assertEqual(final["text"], EXPECTED_TEXT)
        self.assertTrue(final["final"])
        self.assertEqual(parsed[-1]["reason"], "end_of_input")

    def test_json_document(self):
        process = run("transcribe", "--model", str(MODEL), "--input", str(SAMPLE),
                      "--format", "json")
        self.assertEqual(process.returncode, 0, process.stderr)
        payload = json.loads(process.stdout)
        self.assertEqual(payload["transcript"], EXPECTED_TEXT)
        self.assertEqual(payload["protocol"], 1)
        self.assertEqual(payload["model"]["architecture"], "moonshine-v2")
        self.assertEqual(len(payload["text"]), 1)
        self.assertGreater(payload["stats"]["audioSeconds"], 3.0)

    def test_output_file(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / "transcript.txt"
            process = run("transcribe", "--model", str(MODEL), "--input",
                          str(SAMPLE), "--format", "text", "--output", str(target),
                          "--overwrite")
            self.assertEqual(process.returncode, 0, process.stderr)
            self.assertEqual(target.read_text(encoding="utf-8").strip(),
                             EXPECTED_TEXT)

    def test_missing_input_is_exit_4(self):
        process = run("transcribe", "--model", str(MODEL), "--input",
                      str(MODELS / "missing.wav"))
        self.assertEqual(process.returncode, 4)
        self.assertEqual(error_of(process)["code"], "audio_decode_failed")

    def test_corrupt_wave_is_exit_4(self):
        with tempfile.TemporaryDirectory() as temporary:
            broken = Path(temporary) / "broken.wav"
            broken.write_bytes(b"RIFF" + b"\x00" * 40)
            process = run("transcribe", "--model", str(MODEL), "--input",
                          str(broken))
            self.assertEqual(process.returncode, 4)
            self.assertEqual(error_of(process)["code"], "audio_decode_failed")

    def test_word_timestamps_unsupported(self):
        process = run("transcribe", "--model", str(MODEL), "--input", str(SAMPLE),
                      "--timestamps", "word")
        self.assertEqual(process.returncode, 2)
        self.assertEqual(error_of(process)["code"], "unsupported_capability")

    def test_partial_results_unsupported(self):
        process = run("transcribe", "--model", str(MODEL), "--input", str(SAMPLE),
                      "--partial-interval-ms", "500")
        self.assertEqual(process.returncode, 2)
        self.assertEqual(error_of(process)["code"], "unsupported_capability")

    def test_unsupported_backend_is_exit_3(self):
        process = run("transcribe", "--model", str(MODEL), "--input", str(SAMPLE),
                      "--backend", "coreml")
        self.assertEqual(process.returncode, 3)
        self.assertEqual(error_of(process)["code"], "unsupported_backend")


@unittest.skipUnless(AVAILABLE, SKIP_REASON)
class ArgumentErrors(unittest.TestCase):
    def test_no_command(self):
        process = run()
        self.assertEqual(process.returncode, 2)
        self.assertEqual(error_of(process)["code"], "invalid_arguments")

    def test_unknown_option_names_field(self):
        process = run("transcribe", "--model", str(MODEL), "--input", str(SAMPLE),
                      "--nope", "1")
        self.assertEqual(process.returncode, 2)
        error = error_of(process)
        self.assertEqual(error["code"], "invalid_arguments")
        self.assertIn("--nope", error["message"])

    def test_out_of_range_value(self):
        process = run("transcribe", "--model", str(MODEL), "--input", str(SAMPLE),
                      "--threads", "99")
        self.assertEqual(process.returncode, 2)
        self.assertIn("--threads", error_of(process)["message"])

    def test_missing_required_model(self):
        process = run("transcribe", "--input", str(SAMPLE))
        self.assertEqual(process.returncode, 2)
        self.assertIn("--model", error_of(process)["message"])


def serve(commands: list[str], timeout: float = 60.0) -> subprocess.CompletedProcess:
    """Run `serve` while keeping stdin open until the session ends.

    Closing stdin ends a session by design, so commands are written into a live
    pipe and the pipe stays open until the process exits on its own.
    """
    process = subprocess.Popen(
        [str(CLI), "serve", "--model", str(MODEL), "--source", "file",
         "--input", str(SAMPLE)],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        encoding="utf-8",
    )
    assert process.stdin is not None
    for line in commands:
        process.stdin.write(line + "\n")
        process.stdin.flush()
    # Keep stdin open: closing it ends the session before the file is consumed.
    process.wait(timeout=timeout)
    assert process.stdout is not None and process.stderr is not None
    stdout = process.stdout.read()
    stderr = process.stderr.read()
    process.stdin.close()
    process.stdout.close()
    process.stderr.close()
    return subprocess.CompletedProcess(process.args, process.returncode, stdout,
                                       stderr)


@unittest.skipUnless(AVAILABLE, SKIP_REASON)
class ServeProtocol(unittest.TestCase):
    def commands(self) -> list[str]:
        return [
            json.dumps({"type": "get_stats", "requestId": "1"}),
            json.dumps({"type": "pause"}),
            json.dumps({"type": "resume"}),
            json.dumps({"type": "nonsense"}),
        ]

    def test_file_source_lifecycle(self):
        process = serve(self.commands())
        self.assertEqual(process.returncode, 0, process.stderr)
        parsed = events(process.stdout)
        kinds = [event["kind"] for event in parsed]
        self.assertEqual(kinds[0], "ready")
        self.assertEqual(parsed[0]["state"], "ready")
        self.assertIn("listening", [event.get("state") for event in parsed])
        self.assertIn("final", kinds)
        self.assertIn("stats", kinds)
        self.assertEqual(kinds[-1], "stopped")
        errors = [event for event in parsed if event["kind"] == "error"]
        self.assertEqual(len(errors), 1)
        self.assertEqual(errors[0]["code"], "protocol_invalid")
        final = next(event for event in parsed if event["kind"] == "final")
        self.assertEqual(final["text"], EXPECTED_TEXT)

    def test_stop_command(self):
        process = serve([json.dumps({"type": "stop"})])
        self.assertEqual(process.returncode, 0, process.stderr)
        parsed = events(process.stdout)
        self.assertEqual(parsed[-1]["kind"], "stopped")
        self.assertEqual(parsed[-1]["reason"], "stop_command")

    def test_stdin_closed_stops_session(self):
        process = run("serve", "--model", str(MODEL), "--source", "file",
                      "--input", str(SAMPLE), stdin="")
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(process.returncode, 0, process.stderr)
        parsed = events(process.stdout)
        self.assertEqual(parsed[-1]["kind"], "stopped")
        self.assertIn(parsed[-1]["reason"], ("stdin_closed", "end_of_input"))


if __name__ == "__main__":
    unittest.main()
