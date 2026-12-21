#!/usr/bin/env python3
"""Download a pinned Moonshine v2 model from Hugging Face.

The script never guesses a model layout: every artifact is pinned by SHA256 and
written into a directory that receives a normative `model.json` manifest
(DESIGN.md section 4.3) plus a `registry.json` entry so `moonshine-cli models`
can discover it.

Usage:
    python3 scripts/fetch_model.py --list
    python3 scripts/fetch_model.py --model moonshine-v2-tiny-en
    python3 scripts/fetch_model.py --model moonshine-v2-tiny-en --output DIR

Exit codes: 0 success, 2 invalid arguments, 3 download/verification failure.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import sys
import tempfile
import urllib.error
import urllib.request
from pathlib import Path

HF_BASE = "https://huggingface.co"

LICENSE_NAME = "MIT"
LICENSE_URL = "https://github.com/usefulsensors/moonshine/blob/main/LICENSE"

# Pinned artifacts. `path` is the upstream file name; `target` is the canonical
# name used by the manifest and on disk.
MODELS = {
    "moonshine-v2-tiny-en": {
        "name": "Moonshine v2 Tiny (English)",
        "family": "moonshine-v2-tiny",
        "language": "en",
        "upstream": {
            "repository": "csukuangfj2/sherpa-onnx-moonshine-tiny-en-quantized-2026-02-27",
            "revision": "main",
        },
        "files": {
            "encoder": {
                "path": "encoder_model.ort",
                "sha256": "94e90a4654fc45cdfedb77c4c08e1739f48862998e58fada384b25118134f221",
                "size": 13281600,
            },
            "merged_decoder": {
                "path": "decoder_model_merged.ort",
                "sha256": "cf524c4862d36e9e5ab032eddc73637efd822d70e868ac575cf1a46e1e4708a0",
                "size": 30412256,
            },
            "tokens": {
                "path": "tokens.txt",
                "sha256": "2870d843e14c1e187bf1913a521562a63b53933814bd7f2145120468f494a049",
                "size": 549350,
            },
        },
        "sample": {
            "path": "test_wavs/0.wav",
            "target": "test-0.wav",
            "sha256": "148b936b43ce7c546a866e64da059f0458aee2d65e617f16e9d94f06e8d99ed6",
        },
    },
    "moonshine-v2-base-en": {
        "name": "Moonshine v2 Base (English)",
        "family": "moonshine-v2-base",
        "language": "en",
        "upstream": {
            "repository": "csukuangfj2/sherpa-onnx-moonshine-base-en-quantized-2026-02-27",
            "revision": "main",
        },
        "files": {
            "encoder": {
                "path": "encoder_model.ort",
                "sha256": "7c66495948d0d08ec1af454cd4b5514862ae6511e94712a60e6d83eaec8dc8cf",
                "size": 31326816,
            },
            "merged_decoder": {
                "path": "decoder_model_merged.ort",
                "sha256": "d9d7b333af34bc552580576ddcf248a1c6c839e0d3b43b09afb9376ed009899d",
                "size": 109424400,
            },
            "tokens": {
                "path": "tokens.txt",
                "sha256": "2870d843e14c1e187bf1913a521562a63b53933814bd7f2145120468f494a049",
                "size": 549350,
            },
        },
        "sample": {
            "path": "test_wavs/0.wav",
            "target": "test-0.wav",
            "sha256": "148b936b43ce7c546a866e64da059f0458aee2d65e617f16e9d94f06e8d99ed6",
        },
    },
}


def sha256_of(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def download(url: str, destination: Path, expected_sha: str, size: int | None) -> None:
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.exists():
        actual = sha256_of(destination)
        if actual == expected_sha:
            return
        print(f"  replacing {destination.name}: checksum mismatch", file=sys.stderr)
        destination.unlink()

    print(f"  downloading {url}")
    handle, temporary = tempfile.mkstemp(dir=str(destination.parent))
    os.close(handle)
    temporary_path = Path(temporary)
    try:
        request = urllib.request.Request(url, headers={"User-Agent": "moonshine-cli"})
        with urllib.request.urlopen(request, timeout=120) as response:
            with temporary_path.open("wb") as output:
                shutil.copyfileobj(response, output, 1 << 20)
        actual = sha256_of(temporary_path)
        if actual != expected_sha:
            raise RuntimeError(
                f"checksum mismatch for {destination.name}: expected "
                f"{expected_sha}, got {actual}"
            )
        if size is not None and temporary_path.stat().st_size != size:
            raise RuntimeError(
                f"size mismatch for {destination.name}: expected {size}, got "
                f"{temporary_path.stat().st_size}"
            )
        shutil.move(str(temporary_path), str(destination))
    finally:
        if temporary_path.exists():
            temporary_path.unlink()


def resolve_url(repository: str, upstream_path: str, revision: str) -> str:
    return f"{HF_BASE}/{repository}/resolve/{revision}/{upstream_path}"


def build_manifest(model_id: str, spec: dict) -> dict:
    files = {}
    for key, entry in spec["files"].items():
        files[key] = {
            "path": entry["path"],
            "sha256": entry["sha256"],
            "size": entry["size"],
            "required": True,
        }
    return {
        "schema_version": 1,
        "id": model_id,
        "name": spec["name"],
        "family": spec["family"],
        "architecture": "moonshine-v2",
        "engine": "sherpa-onnx",
        "engine_api": "offline-recognizer",
        "language": spec["language"],
        "languages": [spec["language"]],
        "sample_rate": 16000,
        "channels": 1,
        "status": "stable",
        "files": files,
        "capabilities": {
            "offline": True,
            "utterance": True,
            "native_streaming": False,
            "partial_results": False,
            "segment_timestamps": True,
            "word_timestamps": False,
            "diarization": False,
            "language_detection": False,
        },
        "license": {
            "name": LICENSE_NAME,
            "url": LICENSE_URL,
            "redistribution_allowed": True,
        },
        "upstream": {
            "repository": spec["upstream"]["repository"],
            "revision": spec["upstream"]["revision"],
        },
    }


def update_registry(models_root: Path, model_id: str, manifest_path: Path,
                    display_name: str) -> Path:
    registry_path = models_root / "registry.json"
    registry = {"schema_version": 1, "models": []}
    if registry_path.exists():
        registry = json.loads(registry_path.read_text(encoding="utf-8"))
    entries = [entry for entry in registry.get("models", [])
               if entry.get("id") != model_id]
    entries.append({
        "id": model_id,
        "name": display_name,
        "manifest": os.path.relpath(manifest_path, models_root),
        "status": "installed",
    })
    entries.sort(key=lambda entry: entry["id"])
    registry["schema_version"] = 1
    registry["models"] = entries
    registry_path.write_text(json.dumps(registry, indent=2) + "\n", encoding="utf-8")
    return registry_path


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--list", action="store_true", help="list pinned models")
    parser.add_argument("--model", help="model id to fetch")
    parser.add_argument("--output", help="model store directory")
    parser.add_argument("--force", action="store_true",
                        help="re-verify and rewrite files even if present")
    args = parser.parse_args(argv)

    if args.list:
        for model_id, spec in MODELS.items():
            print(f"{model_id}\t{spec['name']}\t{spec['upstream']['repository']}")
        return 0

    if not args.model:
        parser.error("--model is required unless --list is used")
    if args.model not in MODELS:
        print(f"unknown model: {args.model}", file=sys.stderr)
        return 2

    spec = MODELS[args.model]
    for key, entry in spec["files"].items():
        if entry.get("unverified"):
            print(
                f"model {args.model} is not pinned: files.{key} has no verified "
                "SHA256",
                file=sys.stderr,
            )
            return 3

    models_root = Path(args.output or os.environ.get("MOONSHINE_MODELS") or
                       (Path.home() / "MoonshineModels")).expanduser()
    model_dir = models_root / args.model
    model_dir.mkdir(parents=True, exist_ok=True)

    print(f"{args.model} -> {model_dir}")
    try:
        for key, entry in spec["files"].items():
            download(
                resolve_url(spec["upstream"]["repository"], entry["path"],
                            spec["upstream"]["revision"]),
                model_dir / entry["path"],
                entry["sha256"],
                entry["size"],
            )
        sample = spec.get("sample")
        if sample:
            download(
                resolve_url(spec["upstream"]["repository"], sample["path"],
                            spec["upstream"]["revision"]),
                model_dir / sample["target"],
                sample["sha256"],
                None,
            )
    except (urllib.error.URLError, RuntimeError, OSError) as error:
        print(f"download failed: {error}", file=sys.stderr)
        return 3

    manifest = build_manifest(args.model, spec)
    manifest_path = model_dir / "model.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n",
                             encoding="utf-8")
    registry_path = update_registry(models_root, args.model, manifest_path,
                                    spec["name"])
    print(f"manifest: {manifest_path}")
    print(f"registry: {registry_path}")
    print(f"\nverify with: moonshine-cli models validate --model {model_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
