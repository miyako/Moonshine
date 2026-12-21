# **Moonshine — 4D Component**

## **Full developer implementation specification**

Project: Moonshine.4dbase · Executable: moonshine-cli · Engine: sherpa-onnx · Implementation: C++17 · Protocol: versioned NDJSON



Implementation specification

CPU-first native deployment



## **1. Project definition**

The objective is to create a production-quality 4D component exposing the Moonshine v2 speech-recognition model family through a native executable backed by sherpa-onnx.

The component must provide:

- Offline transcription of audio files.
- Continuous microphone capture with utterance-based recognition.
- A persistent CLI process with a single loaded model.
- A stable JSONL interface shared by the CLI and 4D component.
- Native C++ inference, without Python, Node.js or a managed runtime.
- macOS Universal binaries (arm64 and x86_64).
- Windows x64 binaries.
- Static linkage wherever technically and legally practical.
- A model manifest and explicit compatibility registry.
- A 4D API independent of the inference engine.

The component should follow the architectural conventions of:

- `miyako/Transcribepsy2`
- `miyako/Parakeet`
- `miyako/4d-component-template`

It should not introduce a different IPC architecture simply because the underlying engine is different.

### **1.1 Product identity**

| Property           | Specification              |
| ------------------ | -------------------------- |
| Component          | `Moonshine.4dbase`         |
| Namespace          | `Moonshine`                |
| Public class       | `cs.Moonshine.Transcriber` |
| Executable         | `moonshine-cli`            |
| Language           | C++17                      |
| Inference engine   | sherpa-onnx                |
| Inference API      | OfflineRecognizer          |
| Model family       | Moonshine v2               |
| IPC                | Versioned NDJSON           |
| Process management | `4D.SystemWorker`          |
| macOS              | Universal arm64 + x86_64   |
| Windows            | x64                        |
| Model distribution | Separate from component    |

## **2. Important engineering correction: Moonshine's two inference paths**

There is an important distinction that must be preserved in this implementation.

Moonshine v2 itself supports incremental audio processing and caching for streaming applications. The upstream Moonshine Voice framework provides a C++ implementation of this functionality.

However, the sherpa-onnx Moonshine v2 example uses `OfflineRecognizer`, with encoder, merged decoder and token files.

These are different execution paths.

For this project, sherpa-onnx is the selected engine. Consequently:

| Capability                 | v1            |
| -------------------------- | ------------- |
| Offline file transcription | Supported     |
| Microphone capture         | Supported     |
| Continuous capture         | Supported     |
| VAD segmentation           | Supported     |
| Utterance transcription    | Supported     |
| Incremental model decoding | Not supported |
| Native token streaming     | Not supported |
| Partial hypotheses         | Not supported |
| Word timestamps            | Not supported |
| Speaker diarization        | Not supported |

Do not manufacture partial results by splitting completed transcripts.

If native incremental Moonshine inference is required later, it should be a separate engine adapter using Moonshine's own C++ core, not a misleading extension of the sherpa-onnx offline interface.

This separation allows the 4D public API to remain stable while different inference adapters are developed later.

## **3. Repository and source organization**

The implementation repository should be organized as follows:

```
Moonshine/
├── README.md
├── DESIGN.md
├── LICENSE
├── NOTICE
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/
│   ├── Dependencies.cmake
│   ├── Platform.cmake
│   ├── StaticLinkage.cmake
│   └── Version.cmake
│
├── cli/
│   ├── CMakeLists.txt
│   ├── include/
│   │   └── moonshine/
│   │       ├── audio.hpp
│   │       ├── audio_capture.hpp
│   │       ├── audio_decoder.hpp
│   │       ├── audio_segmenter.hpp
│   │       ├── backend.hpp
│   │       ├── capabilities.hpp
│   │       ├── cli.hpp
│   │       ├── config.hpp
│   │       ├── error.hpp
│   │       ├── manifest.hpp
│   │       ├── model_registry.hpp
│   │       ├── protocol.hpp
│   │       ├── recognizer.hpp
│   │       ├── session.hpp
│   │       └── statistics.hpp
│   │
│   └── src/
│       ├── main.cpp
│       ├── cli.cpp
│       ├── config.cpp
│       ├── manifest.cpp
│       ├── model_registry.cpp
│       ├── recognizer.cpp
│       ├── session.cpp
│       ├── statistics.cpp
│       │
│       ├── audio/
│       │   ├── audio_capture.cpp
│       │   ├── audio_decoder.cpp
│       │   ├── audio_mixer.cpp
│       │   ├── audio_resampler.cpp
│       │   └── audio_segmenter.cpp
│       │
│       ├── inference/
│       │   ├── sherpa_recognizer.cpp
│       │   ├── moonshine_adapter.cpp
│       │   └── model_validator.cpp
│       │
│       ├── protocol/
│       │   ├── event.cpp
│       │   ├── command.cpp
│       │   ├── jsonl_reader.cpp
│       │   └── jsonl_writer.cpp
│       │
│       └── platform/
│           ├── platform.cpp
│           ├── macos.cpp
│           └── windows.cpp
│
├── component/
│   └── Moonshine.4dbase/
│       ├── manifest.json
│       ├── Classes/
│       │   └── Transcriber/
│       │       └── Transcriber.4dm
│       └── Resources/
│           ├── bin/
│           │   ├── macOS/
│           │   │   └── moonshine-cli
│           │   └── Windows/
│           │       └── moonshine-cli.exe
│           ├── models/
│           │   └── registry.json
│           └── licenses/
│
├── models/
│   ├── registry.json
│   └── manifests/
│
├── tests/
│   ├── unit/
│   ├── integration/
│   ├── audio/
│   ├── protocol/
│   ├── model/
│   ├── component/
│   └── fixtures/
│
├── scripts/
│   ├── build-macos-universal.sh
│   ├── build-windows-x64.ps1
│   ├── verify-static-linkage.sh
│   ├── verify-models.py
│   └── package-component.py
│
└── third_party/
    └── README.md
```

Third-party source should be acquired through pinned Git submodules or reproducible CMake dependency declarations. Do not commit ONNX Runtime binaries, sherpa-onnx build products or model weights into the source repository.

## **4. Model compatibility and distribution**

### **4.1 Supported architecture**

The v1 adapter supports only:

```
architecture: moonshine-v2
engine: sherpa-onnx
recognizer: OfflineRecognizer
```

Moonshine v1 is explicitly excluded.

The distinction matters because sherpa-onnx has separate configurations for Moonshine v1 and v2.

The v2 configuration requires:

- Encoder ONNX model.
- Merged decoder ONNX model.
- Tokens file.

It must not be supplied with the v1 preprocessor, cached decoder or uncached decoder.

### **4.2 Model directory**

Canonical directory:

```
moonshine-v2-tiny-en/
    model.json
    encoder.onnx
    decoder_model_merged.onnx
    tokens.txt
    LICENSE
    README.md
```

These are canonical component filenames. The manifest maps them to the actual upstream artifact filenames, which must be preserved and verified during installation.

### **4.3 Model manifest schema**

The following is the normative manifest format:

```
{
  "schema_version": 1,
  "id": "moonshine-v2-tiny-en",
  "name": "Moonshine v2 Tiny English",
  "family": "moonshine",
  "architecture": "moonshine-v2",
  "engine": "sherpa-onnx",
  "engine_api": "offline-recognizer",
  "language": "en",
  "languages": ["en"],
  "task": "transcription",
  "sample_rate": 16000,
  "channels": 1,
  "audio_type": "float32",
  "files": {
    "encoder": {
      "path": "encoder.onnx",
      "required": true,
      "sha256": "REPLACE_WITH_VERIFIED_SHA256",
      "size": 0
    },
    "merged_decoder": {
      "path": "decoder_model_merged.onnx",
      "required": true,
      "sha256": "REPLACE_WITH_VERIFIED_SHA256",
      "size": 0
    },
    "tokens": {
      "path": "tokens.txt",
      "required": true,
      "sha256": "REPLACE_WITH_VERIFIED_SHA256",
      "size": 0
    }
  },
  "capabilities": {
    "offline": true,
    "utterance": true,
    "native_streaming": false,
    "partial_results": false,
    "segment_timestamps": false,
    "word_timestamps": false,
    "diarization": false,
    "language_detection": false
  },
  "runtime": {
    "minimum_sherpa_onnx_version": "2.0.4",
    "onnx_opset": null,
    "providers": ["cpu"]
  },
  "license": {
    "name": "VERIFY_UPSTREAM_MODEL_LICENSE",
    "url": "VERIFY_UPSTREAM_LICENSE_URL",
    "redistribution_allowed": false
  },
  "upstream": {
    "repository": "moonshine-ai/moonshine-v2",
    "revision": "PINNED_MODEL_REVISION",
    "artifact_repository": "PINNED_ARTIFACT_REPOSITORY"
  },
  "status": "experimental"
}
```

The example is a schema template, not a claim that the named Tiny artifact or hashes have already been verified.

The model registry must not publish an artifact as supported until its exact model files have been downloaded, hashed, loaded and tested.

### **4.4 Model registry**

`registry.json`:

```
{
  "schema_version": 1,
  "models": [
    {
      "id": "moonshine-v2-tiny-en",
      "manifest": "manifests/moonshine-v2-tiny-en.json",
      "status": "experimental"
    },
    {
      "id": "moonshine-v2-small-en",
      "manifest": "manifests/moonshine-v2-small-en.json",
      "status": "experimental"
    }
  ]
}
```

Do not assume the Tiny and Small variants are both available through the same sherpa-onnx artifact repository. The registry must reflect verified downloadable artifacts, not model names inferred from Moonshine Voice.

### **4.5 Model validation**

`ModelValidator` must check:

1. Manifest exists.
2. JSON parses successfully.
3. Schema version is supported.
4. Architecture is `moonshine-v2`.
5. Engine identifier matches the component.
6. Encoder exists and is a regular file.
7. Merged decoder exists and is a regular file.
8. Tokens exist and are a regular file.
9. Checksums match when supplied.
10. File sizes match when supplied.
11. No required file is outside the model directory.
12. The model's license metadata is present.
13. The sherpa-onnx configuration validates.
14. A recognizer can actually be initialized.

Model validation must distinguish between:

- `valid`: structural and checksum checks pass.
- `loadable`: sherpa-onnx successfully initializes the model.
- `verified`: the model also passes the component's audio regression tests.

A structurally valid model is not automatically a verified model.

### **4.6 Model distribution policy**

The component ZIP must not include model weights.

Users install models separately.

V1 must support local models and offline operation. It must not download models automatically.

An explicit future `models download` command may be added, but must require:

- Explicit model ID.
- Official artifact URL.
- Pinned revision.
- SHA-256 verification.
- License acceptance where required.
- Atomic installation.
- No replacement of an existing model without explicit authorization.

## **5. CLI implementation contract**

### **5.1 Executable**

```
moonshine-cli
```

Version format:

```
moonshine-cli 1.0.0
protocol 1
sherpa-onnx 2.0.4
```

The actual sherpa version must be compiled into the executable from the pinned source revision.

### **5.2 Commands**

All commands must be implemented:

```
moonshine-cli --version
moonshine-cli --help

moonshine-cli devices
moonshine-cli permission
moonshine-cli permission --request
moonshine-cli backends

moonshine-cli models list
moonshine-cli models info --model PATH
moonshine-cli models validate --model PATH

moonshine-cli check --model PATH

moonshine-cli transcribe \
  --model PATH \
  --input AUDIO

moonshine-cli serve \
  --model PATH

moonshine-cli doctor
```

The `models` commands operate on locally installed models in v1.

`permission --request` is interactive and must never be invoked implicitly by 4D application startup.

### **5.3 Global options**

| Argument      | Type | Default | Contract                         |
| ------------- | ---- | ------- | -------------------------------- |
| `--help`      | Flag | false   | Display help                     |
| `--version`   | Flag | false   | Display version                  |
| `--verbose`   | Flag | false   | Diagnostic verbosity             |
| `--log-level` | Enum | `warn`  | `error`, `warn`, `info`, `debug` |
| `--json`      | Flag | false   | Machine-readable command output  |

### **5.4 Recognition options**

| Argument       | Type    | Default  | Valid range / values            |
| -------------- | ------- | -------- | ------------------------------- |
| `--model`      | Path    | Required | Existing model directory        |
| `--model-id`   | String  | None     | Registry identifier             |
| `--model-type` | Enum    | `auto`   | `auto`, `moonshine-v2`          |
| `--encoder`    | Path    | Manifest | Existing ONNX file              |
| `--decoder`    | Path    | Manifest | Merged decoder ONNX             |
| `--tokens`     | Path    | Manifest | Existing tokens file            |
| `--language`   | String  | Manifest | Exact model language or `auto`  |
| `--backend`    | Enum    | `cpu`    | `auto`, `cpu`, `coreml`, `cuda` |
| `--threads`    | Integer | `2`      | `1–64`                          |
| `--debug`      | Flag    | false    | Enable engine diagnostics       |

The public option `--decoder` refers to the merged decoder. Internally it maps to `model_config.moonshine.merged_decoder`.

The CLI must reject v1-only decoder options and unsupported language overrides.

For v1, `--language auto` may only be accepted if the selected model and adapter actually support automatic language selection. Otherwise it must fail with `unsupported_language_mode`.

### **5.5 Audio and segmentation options**

| Argument                | Type    | Default                | Valid range          |
| ----------------------- | ------- | ---------------------- | -------------------- |
| `--source`              | Enum    | `mic`                  | `mic`                |
| `--input`               | Path    | Required for file mode | Supported audio file |
| `--device`              | String  | `default`              | Enumerated device    |
| `--sample-rate`         | Integer | Device native          | 8,000–192,000        |
| `--channels`            | Integer | Device native          | 1–8                  |
| `--chunk-ms`            | Integer | `100`                  | 10–1,000             |
| `--vad`                 | Enum    | `energy`               | `off`, `energy`      |
| `--vad-threshold-db`    | Float   | `-45`                  | -90 to -10           |
| `--vad-hangover-ms`     | Integer | `600`                  | 100–3,000            |
| `--pre-roll-ms`         | Integer | `300`                  | 0–2,000              |
| `--min-utterance-ms`    | Integer | `200`                  | 100–5,000            |
| `--max-utterance-ms`    | Integer | `20,000`               | 2,000–60,000         |
| `--max-queue-ms`        | Integer | `5,000`                | 500–30,000           |
| `--timestamps`          | Enum    | `none`                 | `none`, `segment`    |
| `--partial-interval-ms` | Integer | `0`                    | Must be zero         |
| `--stats-interval-ms`   | Integer | `0`                    | 0–60,000             |

`--partial-interval-ms` is deliberately retained for CLI vocabulary compatibility with the other components. Any nonzero value must fail with `unsupported_capability`.

`--timestamps segment` means timestamps derived from the audio segmenter, not model-generated word alignment.

### **5.6 Runtime and output options**

| Argument        | Type | Default          |
| --------------- | ---- | ---------------- |
| `--format`      | Enum | `jsonl`          |
| `--output`      | Path | stdout           |
| `--cache-dir`   | Path | Platform default |
| `--offline`     | Flag | true             |
| `--overwrite`   | Flag | false            |
| `--no-progress` | Flag | false            |

Supported formats:

```
json
jsonl
text
```

For `serve`, `jsonl` is mandatory.

For `transcribe`, `jsonl` is the default and `json` returns one consolidated document.

### **5.7 Command behavior**

`check`

Loads and validates the model without capturing audio.

It must return a nonzero exit status if the model cannot be initialized.

`transcribe`

Loads the model once, reads the complete audio input, transcribes it, emits a final event and terminates.

Example:

```
moonshine-cli transcribe \
  --model ./models/moonshine-v2-tiny-en \
  --input ./audio/meeting.wav \
  --backend cpu \
  --threads 4 \
  --timestamps segment \
  --format jsonl
```

`serve`

Loads the model once, initializes the microphone and enters the listening state.

Example:

```
moonshine-cli serve \
  --model ./models/moonshine-v2-tiny-en \
  --source mic \
  --language en \
  --backend cpu \
  --threads 4 \
  --vad energy \
  --timestamps segment
```

`serve` is a long-lived process. It is not an HTTP or TCP server.

It must not reload the model between utterances.

### **5.8 Exit codes**

| Code | Meaning                                   |
| ---- | ----------------------------------------- |
| 0    | Success / graceful shutdown               |
| 1    | General runtime error                     |
| 2    | Invalid arguments                         |
| 3    | Model missing, invalid or incompatible    |
| 4    | Audio input, device or permission failure |
| 5    | Inference failure                         |
| 6    | Protocol failure                          |
| 7    | Output failure                            |
| 8    | Unsupported capability                    |
| 130  | Interrupted                               |

All error codes must be tested and documented.

## **6. JSONL protocol specification**

### **6.1 Transport requirements**

The CLI communicates with the 4D host using standard process streams.

| Channel | Purpose          |
| ------- | ---------------- |
| stdin   | Control commands |
| stdout  | NDJSON events    |
| stderr  | Diagnostics      |

Requirements:

- UTF-8 encoding.
- One JSON object per line.
- LF (`\n`) termination.
- Flush after every emitted event.
- Strictly increasing sequence numbers.
- One session identifier per process.
- No diagnostic output on stdout.
- Maximum event size: 256 KiB.
- No binary PCM mixed into the control channel.
- Malformed input must not crash the process.

The protocol version is `1`.

### **6.2 Canonical event envelope**

All events must contain:

```
{
  "protocol": 1,
  "kind": "ready",
  "seq": 1,
  "session": "550e8400-e29b-41d4-a716-446655440000",
  "timestamp": "2026-12-21T17:00:00+09:00"
}
```

| Field       | Type    | Required | Description            |
| ----------- | ------- | -------- | ---------------------- |
| `protocol`  | Integer | Yes      | Protocol version       |
| `kind`      | String  | Yes      | Event type             |
| `seq`       | Integer | Yes      | Session event sequence |
| `session`   | String  | Yes      | UUID                   |
| `timestamp` | String  | Yes      | ISO 8601 timestamp     |

Sequence numbers start at 1 and increment for every emitted event, including status and statistics events.

The event writer is the sole owner of sequence allocation.

### **6.3&#x20;**`ready`**&#x20;event**

Emitted exactly once, after:

1. Manifest validation.
2. Model initialization.
3. Audio subsystem initialization.
4. Audio source initialization.
5. Session creation.

```
{
  "protocol": 1,
  "kind": "ready",
  "seq": 1,
  "session": "550e8400-e29b-41d4-a716-446655440000",
  "timestamp": "2026-12-21T17:00:00+09:00",
  "version": "1.0.0",
  "engine": "sherpa-onnx",
  "engine_version": "2.0.4",
  "model": "moonshine-v2-tiny-en",
  "model_type": "moonshine-v2",
  "language": "en",
  "backend": "cpu",
  "source": "mic",
  "sample_rate": 16000,
  "channels": 1,
  "strategy": "vad-utterance",
  "capabilities": {
    "offline": true,
    "continuous_capture": true,
    "utterance_recognition": true,
    "native_streaming": false,
    "partial_results": false,
    "segment_timestamps": true,
    "word_timestamps": false,
    "diarization": false,
    "language_detection": false
  },
  "effective_options": {
    "threads": 4,
    "vad": "energy",
    "vad_hangover_ms": 600,
    "pre_roll_ms": 300,
    "max_utterance_ms": 20000
  }
}
```

`backend` must report the actual selected provider, not merely the requested provider.

### **6.4&#x20;**`status`**&#x20;event**

```
{
  "protocol": 1,
  "kind": "status",
  "seq": 2,
  "session": "...",
  "timestamp": "...",
  "state": "listening"
}
```

Allowed states:

```
starting
listening
speech_detected
processing
paused
stopping
stopped
error
```

### **6.5&#x20;**`speech`**&#x20;event**

```
{
  "protocol": 1,
  "kind": "speech",
  "seq": 3,
  "session": "...",
  "timestamp": "...",
  "state": "started",
  "id": "utt-000001",
  "t0": 1200
}
```

The corresponding end event:

```
{
  "protocol": 1,
  "kind": "speech",
  "seq": 4,
  "session": "...",
  "timestamp": "...",
  "state": "ended",
  "id": "utt-000001",
  "t0": 1200,
  "t1": 3600
}
```

Speech detection events are optional when VAD is disabled.

### **6.6&#x20;**`final`**&#x20;event**

This is the primary recognition event.

```
{
  "protocol": 1,
  "kind": "final",
  "seq": 5,
  "session": "...",
  "timestamp": "...",
  "id": "utt-000001",
  "t0": 1200,
  "t1": 3600,
  "durationMs": 2400,
  "text": "We need to review the release.",
  "language": "en",
  "isFinal": true
}
```

Contract:

| Field        | Type           | Description                 |
| ------------ | -------------- | --------------------------- |
| `id`         | String         | Unique utterance identifier |
| `t0`         | Integer        | Start time in milliseconds  |
| `t1`         | Integer        | End time in milliseconds    |
| `durationMs` | Integer        | Utterance duration          |
| `text`       | String         | UTF-8 transcript            |
| `language`   | String or null | Model language              |
| `isFinal`    | Boolean        | Always true                 |

All times are relative to the beginning of the audio session.

A final event must be emitted exactly once for each successfully processed utterance, including the final pending utterance during graceful shutdown.

Empty or whitespace-only recognition results should not produce a normal transcript event. They should increment the empty-result statistic.

### **6.7&#x20;**`progress`**&#x20;event**

For one-shot transcription:

```
{
  "protocol": 1,
  "kind": "progress",
  "seq": 6,
  "session": "...",
  "timestamp": "...",
  "completed": 12000,
  "total": 45000,
  "unit": "milliseconds"
}
```

Progress events must not be emitted for every audio frame.

### **6.8&#x20;**`stats`**&#x20;event**

```
{
  "protocol": 1,
  "kind": "stats",
  "seq": 7,
  "session": "...",
  "timestamp": "...",
  "audioSeconds": 45.0,
  "processedSeconds": 3.4,
  "rtf": 0.0756,
  "queueDepth": 0,
  "droppedSamples": 0,
  "completedUtterances": 5,
  "failedUtterances": 0,
  "averageInferenceMs": 680,
  "peakInferenceMs": 920
}
```

`rtf` is calculated as:

\\[ RTF=\frac{\text{inference wall time}}{\text{audio duration}} \\]

Do not include model-loading time in inference RTF. Report model initialization separately.

### **6.9&#x20;**`warning`**&#x20;event**

```
{
  "protocol": 1,
  "kind": "warning",
  "seq": 8,
  "session": "...",
  "timestamp": "...",
  "code": "audio_overrun",
  "message": "Audio backlog exceeded the configured limit",
  "fatal": false
}
```

Warnings must have stable machine-readable codes.

Required codes:

```
audio_overrun
empty_transcript
device_changed
model_slow
audio_clipped
```

### **6.10&#x20;**`error`**&#x20;event**

```
{
  "protocol": 1,
  "kind": "error",
  "seq": 9,
  "session": "...",
  "timestamp": "...",
  "code": "model_load_failed",
  "message": "Unable to initialize the Moonshine model",
  "fatal": true,
  "details": {
    "model": "moonshine-v2-tiny-en"
  }
}
```

Required error codes:

```
invalid_arguments
manifest_invalid
model_missing
model_checksum_failed
model_incompatible
model_load_failed
unsupported_language
unsupported_backend
unsupported_capability
audio_device_not_found
audio_permission_denied
audio_initialization_failed
audio_decode_failed
audio_overrun
inference_failed
protocol_invalid
output_failed
internal_error
```

Error messages are for diagnostics. Application logic must use the `code` field.

### **6.11&#x20;**`stopped`**&#x20;event**

```
{
  "protocol": 1,
  "kind": "stopped",
  "seq": 10,
  "session": "...",
  "timestamp": "...",
  "reason": "requested",
  "audioSeconds": 45.0,
  "wallSeconds": 8.2,
  "completedUtterances": 5
}
```

Reasons:

```
requested
eof
interrupted
error
```

### **6.12 Prohibited events in v1**

The following must not be emitted:

```
partial
word
speaker
diarization
translation
intent
```

These capabilities do not exist in the selected v1 adapter.

### **6.13 JSONL schema files**

Ship formal JSON Schema files:

```
protocol/
  schemas/
    envelope.schema.json
    ready.schema.json
    status.schema.json
    speech.schema.json
    final.schema.json
    progress.schema.json
    stats.schema.json
    warning.schema.json
    error.schema.json
    stopped.schema.json
    command.schema.json
```

The JSON Schema dialect should be Draft 2020-12.

Every example in this document must become a protocol fixture and pass schema validation.

## **7. Control protocol**

### **7.1 Commands**

The CLI accepts JSON objects on stdin.

```
{"cmd":"pause"}
{"cmd":"resume"}
{"cmd":"flush"}
{"cmd":"get_stats"}
{"cmd":"stop"}
```

All commands must be one complete JSON object per line.

Optional request identifiers are supported:

```
{
  "cmd": "get_stats",
  "request_id": "req-0001"
}
```

The CLI returns a `stats` event with the matching `request_id` when applicable.

### **7.2 Command behavior**

| Command     | Behavior                                              |
| ----------- | ----------------------------------------------------- |
| `pause`     | Stop microphone acquisition; drain existing inference |
| `resume`    | Resume microphone acquisition                         |
| `flush`     | Finalize the current VAD segment                      |
| `get_stats` | Emit current statistics                               |
| `stop`      | Gracefully terminate the session                      |

`flush` must not discard audio.

`pause` must not silently lose buffered audio.

`stop` must:

1. Stop audio acquisition.
2. Finalize any pending utterance.
3. Wait for queued inference.
4. Emit pending final events.
5. Emit final statistics.
6. Emit `stopped`.
7. Exit with code zero.

### **7.3 Command validation**

Unknown commands must generate a nonfatal `warning` or a protocol error according to the validation category.

Malformed JSON must produce `protocol_invalid`.

Repeated `stop` commands must be idempotent.

Commands arriving after shutdown begins must not restart processing.

## **8. C++ implementation specification**

### **8.1 Language and coding standards**

- C++17.
- RAII for all resource management.
- No global mutable inference state.
- No raw ownership of model resources.
- No detached threads.
- No exceptions crossing public subsystem boundaries.
- `std::unique_ptr` for exclusive ownership.
- `std::shared_ptr` only where shared lifetime is required.
- `std::chrono` for timing.
- UTF-8 for external text.
- Fixed-width integers for protocol and timing fields.

Use an internal `Result<T, Error>` abstraction or equivalent explicit error handling.

### **8.2 Core data types**

`audio.hpp`

```
#pragma once

#include <cstdint>
#include <vector>
#include <string>

namespace moonshine {

struct AudioBuffer {
    std::vector<float> samples;
    int32_t sample_rate = 16000;
    int32_t channels = 1;

    uint64_t first_sample = 0;
    uint64_t sample_count = 0;

    double StartSeconds() const;
    double EndSeconds() const;
    double DurationSeconds() const;

    bool Validate() const;
};

struct AudioSegment {
    uint64_t id = 0;
    AudioBuffer audio;

    int64_t start_ms = 0;
    int64_t end_ms = 0;

    bool forced_boundary = false;
};

struct Transcript {
    uint64_t id = 0;

    std::string text;
    std::string language;

    int64_t start_ms = 0;
    int64_t end_ms = 0;

    bool is_final = true;
};

}
```

Audio sample values must be finite and normalized to `[-1.0, 1.0]`.

The canonical inference format is 16 kHz mono float32.

### **8.3 Error abstraction**

`error.hpp`

```
#pragma once

#include <string>

namespace moonshine {

enum class ErrorCode {
    InvalidArguments,
    ManifestInvalid,
    ModelMissing,
    ModelChecksumFailed,
    ModelIncompatible,
    ModelLoadFailed,
    UnsupportedLanguage,
    UnsupportedBackend,
    UnsupportedCapability,
    AudioDeviceNotFound,
    AudioPermissionDenied,
    AudioInitializationFailed,
    AudioDecodeFailed,
    AudioOverrun,
    InferenceFailed,
    ProtocolInvalid,
    OutputFailed,
    InternalError
};

struct Error {
    ErrorCode code;
    std::string message;
    std::string details;

    bool fatal = true;
};

}
```

All errors must be mapped to the protocol codes in section 6.

### **8.4 Model manifest interface**

`manifest.hpp`

```
#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace moonshine {

struct ModelFile {
    std::string path;
    std::string sha256;
    uint64_t size = 0;
    bool required = true;
};

struct ModelCapabilities {
    bool offline = true;
    bool utterance = true;
    bool native_streaming = false;
    bool partial_results = false;
    bool segment_timestamps = false;
    bool word_timestamps = false;
    bool diarization = false;
    bool language_detection = false;
};

struct ModelManifest {
    int schema_version = 1;

    std::string id;
    std::string name;
    std::string family;
    std::string architecture;
    std::string engine;

    std::string language;
    std::vector<std::string> languages;

    ModelFile encoder;
    ModelFile merged_decoder;
    ModelFile tokens;

    ModelCapabilities capabilities;

    std::string license;
    std::string upstream_repository;
    std::string upstream_revision;

    std::string root_directory;
};

}
```

### **8.5 Model registry interface**

`model_registry.hpp`

```
#pragma once

#include "manifest.hpp"
#include "error.hpp"

#include <string>
#include <vector>
#include <optional>

namespace moonshine {

class ModelRegistry {
public:
    explicit ModelRegistry(std::string registry_path);

    Result<ModelManifest, Error>
    LoadManifest(const std::string& model_directory);

    Result<void, Error>
    ValidateManifest(const ModelManifest& manifest);

    Result<void, Error>
    VerifyChecksums(const ModelManifest& manifest);

    Result<void, Error>
    ValidateModel(const ModelManifest& manifest);

    std::vector<std::string> ListModels() const;

    std::optional<ModelManifest>
    FindModel(const std::string& model_id) const;
};

}
```

The `Result` type used here must be defined centrally and consistently.

All paths must be canonicalized and checked against path traversal. A manifest must not be allowed to reference arbitrary external files unless an explicit CLI override is supplied.

### **8.6 Recognizer interface**

`recognizer.hpp`

```
#pragma once

#include "audio.hpp"
#include "manifest.hpp"
#include "error.hpp"

#include <memory>
#include <string>

namespace moonshine {

struct RecognizerOptions {
    std::string backend = "cpu";
    std::string language = "en";

    int32_t threads = 2;
    bool debug = false;
};

class IRecognizer {
public:
    virtual ~IRecognizer() = default;

    virtual Result<void, Error>
    Initialize(
        const ModelManifest& manifest,
        const RecognizerOptions& options
    ) = 0;

    virtual Result<Transcript, Error>
    Transcribe(const AudioSegment& segment) = 0;

    virtual bool IsInitialized() const noexcept = 0;

    virtual void Shutdown() noexcept = 0;
};

}
```

### **8.7 sherpa-onnx adapter**

`moonshine_adapter.hpp`

```
#pragma once

#include "recognizer.hpp"

#include "sherpa-onnx/csrc/offline-recognizer.h"

namespace moonshine {

class SherpaMoonshineRecognizer final : public IRecognizer {
public:
    SherpaMoonshineRecognizer();
    ~SherpaMoonshineRecognizer() override;

    Result<void, Error>
    Initialize(
        const ModelManifest& manifest,
        const RecognizerOptions& options
    ) override;

    Result<Transcript, Error>
    Transcribe(const AudioSegment& segment) override;

    bool IsInitialized() const noexcept override;

    void Shutdown() noexcept override;

private:
    std::unique_ptr<sherpa_onnx::OfflineRecognizer> recognizer_;

    std::string model_id_;
    std::string language_;

    bool initialized_ = false;
};

}
```

### **8.8 Required sherpa-onnx implementation**

Use the C++ API directly.

The relevant upstream classes are:

```
sherpa_onnx::OfflineRecognizerConfig
sherpa_onnx::OfflineRecognizer
sherpa_onnx::OfflineStream
sherpa_onnx::OfflineRecognitionResult
```

The configuration must use:

```
config.model_config.moonshine.encoder =
    manifest.encoder.path;

config.model_config.moonshine.merged_decoder =
    manifest.merged_decoder.path;

config.model_config.tokens =
    manifest.tokens.path;

config.model_config.provider =
    options.backend;

config.model_config.num_threads =
    options.threads;

config.model_config.debug =
    options.debug;
```

Create the recognizer once:

```
recognizer_ =
    std::make_unique<sherpa_onnx::OfflineRecognizer>(config);
```

For each completed utterance:

```
auto stream = recognizer_->CreateStream();

stream->AcceptWaveform(
    segment.audio.sample_rate,
    segment.audio.samples.data(),
    static_cast<int32_t>(segment.audio.samples.size())
);

recognizer_->DecodeStream(stream.get());

const auto& result = stream->GetResult();

Transcript transcript;
transcript.id = segment.id;
transcript.text = result.text;
transcript.language = language_;
transcript.start_ms = segment.start_ms;
transcript.end_ms = segment.end_ms;
transcript.is_final = true;
```

These calls follow the sherpa-onnx C++ API. The final implementation must compile against the exact pinned headers.

**Critical implementation constraint:** `OfflineStream::AcceptWaveform()` is documented as a single submission of the complete audio waveform. It is not an incremental audio-feed API.

Therefore:

- Accumulate each complete utterance before creating its inference stream.
- Submit the full utterance once.
- Decode it.
- Extract the result.
- Destroy the stream.
- Reuse the recognizer for the next utterance.

Do not feed successive microphone chunks into the same offline stream and assume that this implements streaming.

### **8.9 Thread safety**

The recognizer must not be called concurrently without a verified concurrency guarantee.

V1 should use a single inference worker and serialize calls to `DecodeStream()`.

Audio capture must never execute model inference.

The inference worker receives completed segments through a bounded FIFO queue.

Model initialization occurs before the worker starts accepting segments.

### **8.10 Audio capture interface**

`audio_capture.hpp`

```
#pragma once

#include "audio.hpp"
#include "error.hpp"

#include <functional>
#include <string>

namespace moonshine {

struct AudioDevice {
    std::string id;
    std::string name;
    int32_t channels;
    int32_t sample_rate;
    bool is_default;
};

class IAudioCapture {
public:
    virtual ~IAudioCapture() = default;

    virtual Result<void, Error>
    Initialize(const std::string& device_id) = 0;

    virtual Result<void, Error>
    Start() = 0;

    virtual void Pause() = 0;

    virtual void Resume() = 0;

    virtual void Stop() noexcept = 0;

    virtual std::vector<AudioDevice>
    EnumerateDevices() = 0;
};

}
```

Use a portable audio library such as miniaudio for the initial implementation.

The library must be compiled into the executable rather than distributed as a runtime DLL or dylib.

### **8.11 Audio segmentation**

`audio_segmenter.hpp`

```
#pragma once

#include "audio.hpp"

#include <functional>

namespace moonshine {

struct SegmenterOptions {
    float threshold_db = -45.0f;

    int32_t chunk_ms = 100;
    int32_t hangover_ms = 600;
    int32_t pre_roll_ms = 300;

    int32_t min_utterance_ms = 200;
    int32_t max_utterance_ms = 20000;
};

class AudioSegmenter {
public:
    explicit AudioSegmenter(
        const SegmenterOptions& options
    );

    void Push(
        const float* samples,
        size_t count,
        uint64_t first_sample
    );

    void Flush();

    void Reset();

    void SetOnSpeechStart(
        std::function<void(uint64_t)> callback
    );

    void SetOnSpeechEnd(
        std::function<void(AudioSegment)> callback
    );
};

}
```

The implementation must:

- Maintain a pre-roll buffer.
- Detect speech onset.
- Track silence duration.
- Close segments after the configured hangover.
- Enforce maximum utterance duration.
- Preserve continuous sample timestamps.
- Handle forced boundaries without losing samples.
- Avoid overlapping or duplicated samples between consecutive segments.

Energy VAD is the initial implementation. It should be documented as a lightweight segmentation heuristic, not a neural VAD.

### **8.12 Session interface**

`session.hpp`

```
#pragma once

#include "recognizer.hpp"
#include "audio_capture.hpp"
#include "audio_segmenter.hpp"

#include <atomic>
#include <memory>
#include <thread>

namespace moonshine {

enum class SessionState {
    Created,
    Starting,
    Listening,
    Paused,
    Processing,
    Stopping,
    Stopped,
    Failed
};

class Session {
public:
    explicit Session(SessionConfig config);
    ~Session();

    Result<void, Error> Start();

    Result<void, Error> Pause();
    Result<void, Error> Resume();

    Result<void, Error> Flush();

    void RequestStop() noexcept;

    SessionState GetState() const noexcept;

    SessionStats GetStats() const;

private:
    void AudioLoop();
    void InferenceLoop();
    void EventLoop();

    void OnAudio(
        const float* samples,
        size_t count
    );

    void OnSegment(AudioSegment segment);

    void ProcessSegment(AudioSegment segment);

    void ShutdownWorkers() noexcept;

private:
    std::atomic<SessionState> state_;

    std::unique_ptr<IAudioCapture> capture_;
    std::unique_ptr<AudioSegmenter> segmenter_;
    std::unique_ptr<IRecognizer> recognizer_;

    std::thread inference_thread_;
    std::thread event_thread_;

    SessionConfig config_;
};

}
```

The actual `SessionConfig` and `SessionStats` structures must be defined in their respective headers.

### **8.13 Queue policy**

Use a bounded FIFO queue.

Requirements:

- Maximum pending audio duration is controlled by `--max-queue-ms`.
- Finalized utterances are never silently dropped.
- Queue overflow emits a warning.
- The application must choose an explicit overflow policy.
- The recommended policy is to stop accepting new audio and report a fatal overrun if the queue cannot recover within the configured limit.

Do not silently discard old audio to keep up.

The event writer must preserve event ordering even when inference and audio capture run concurrently.

### **8.14 Audio decoder**

V1 must support:

- WAV PCM16.
- WAV PCM24.
- WAV PCM32.
- WAV float32.

Additional formats such as FLAC and MP3 may be added only after deterministic decoder tests.

The decoder must reject corrupt headers, truncated files, invalid sample rates and non-finite sample values.

Audio conversion must preserve the original timing relationship.

### **8.15 File transcription pipeline**

```
Audio file
    |
    v
AudioDecoder
    |
    v
Channel mixer
    |
    v
Resampler
    |
    v
AudioSegmenter or whole-file segment
    |
    v
OfflineRecognizer
    |
    v
Transcript
    |
    v
JSONL writer
```

Long recordings must not be passed to the model as one unlimited waveform.

The implementation must split recordings into bounded segments. Segment boundaries should prefer detected silence. Forced boundaries must use a documented overlap policy.

For v1, overlap should be disabled by default. If overlap is implemented, duplicate-text reconciliation must be tested before enabling it.

### **8.16 Statistics**

`statistics.hpp` must expose:

```
struct SessionStats {
    double audio_seconds;
    double inference_seconds;
    double real_time_factor;

    uint64_t completed_utterances;
    uint64_t failed_utterances;
    uint64_t empty_results;

    uint64_t dropped_samples;
    uint64_t queue_depth;

    double average_inference_ms;
    double peak_inference_ms;

    double model_load_ms;
};
```

All counters must be thread-safe.

## **9. CMake and static-linkage requirements**

### **9.1 Build philosophy**

The executable should be self-contained and must not require the user to install:

- Python.
- Node.js.
- Rust.
- ONNX Runtime separately.
- sherpa-onnx separately.
- A system-wide audio library.

The recommended build is:

```
moonshine-cli
    ├── application code
    ├── sherpa-onnx static library
    ├── ONNX Runtime static library
    ├── audio capture library
    ├── audio decoding library
    └── required platform libraries
```

Static linkage must be verified at the binary level. `BUILD_SHARED_LIBS=OFF` alone is not proof that every dependency is static.

### **9.2 sherpa-onnx dependency**

Repository:

[k2-fsa/sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx?utm_source=chatgpt.com)

The source tree exposes the following relevant build options:

| Option                                                   | Required value  |
| -------------------------------------------------------- | --------------- |
| `BUILD_SHARED_LIBS`                                      | `OFF`           |
| `SHERPA_ONNX_ENABLE_PYTHON`                              | `OFF`           |
| `SHERPA_ONNX_ENABLE_TESTS`                               | `OFF`           |
| `SHERPA_ONNX_ENABLE_PORTAUDIO`                           | `OFF`           |
| `SHERPA_ONNX_ENABLE_JNI`                                 | `OFF`           |
| `SHERPA_ONNX_ENABLE_WEBSOCKET`                           | `OFF`           |
| `SHERPA_ONNX_ENABLE_GPU`                                 | `OFF`           |
| `SHERPA_ONNX_ENABLE_DIRECTML`                            | `OFF`           |
| `SHERPA_ONNX_ENABLE_TTS`                                 | `OFF`           |
| `SHERPA_ONNX_ENABLE_SPEAKER_DIARIZATION`                 | `OFF`           |
| `SHERPA_ONNX_ENABLE_BINARY`                              | `OFF`           |
| `SHERPA_ONNX_ENABLE_C_API`                               | `OFF`           |
| `SHERPA_ONNX_USE_PRE_INSTALLED_ONNXRUNTIME_IF_AVAILABLE` | `OFF`           |
| `SHERPA_ONNX_USE_STATIC_CRT`                             | `ON` on Windows |

These values are the intended CPU-only product configuration. Any options that are not available in the pinned revision must be removed rather than silently ignored.

The component does not need sherpa's bundled demonstration executables or unrelated inference models.

### **9.3 Pinning requirements**

The build must pin:

- sherpa-onnx commit SHA.
- ONNX Runtime version and artifact checksum.
- CMake version.
- C++ compiler version.
- miniaudio revision.
- JSON library version.
- CLI argument parser version.
- Audio decoder versions.

No floating `master` dependencies in release builds.

Recommended initial pinning:

```
set(SHERPA_ONNX_GIT_TAG
    "REPLACE_WITH_TESTED_COMMIT_SHA"
    CACHE STRING "Pinned sherpa-onnx commit")

set(MINIAUDIO_GIT_TAG
    "REPLACE_WITH_TESTED_TAG"
    CACHE STRING "Pinned miniaudio revision")
```

The release pipeline must reject placeholder revisions.

### **9.4 Top-level CMakeLists.txt**

```
cmake_minimum_required(VERSION 3.24)

project(
    moonshine
    VERSION 1.0.0
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MOONSHINE_BUILD_TESTS
       "Build Moonshine tests" ON)

option(MOONSHINE_STATIC
       "Build static dependency configuration" ON)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

set(SHERPA_ONNX_ENABLE_PYTHON OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_PORTAUDIO OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_JNI OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_WEBSOCKET OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_GPU OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_DIRECTML OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_TTS OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_SPEAKER_DIARIZATION OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_BINARY OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_C_API OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_USE_PRE_INSTALLED_ONNXRUNTIME_IF_AVAILABLE
    OFF CACHE BOOL "" FORCE)

if(WIN32)
    set(SHERPA_ONNX_USE_STATIC_CRT
        ON CACHE BOOL "" FORCE)
endif()

include(FetchContent)

FetchContent_Declare(
    sherpa-onnx
    GIT_REPOSITORY https://github.com/k2-fsa/sherpa-onnx.git
    GIT_TAG ${SHERPA_ONNX_GIT_TAG}
    GIT_SHALLOW FALSE
)

FetchContent_MakeAvailable(sherpa-onnx)

add_subdirectory(cli)

if(MOONSHINE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
```

This is the project configuration baseline. The pinned sherpa-onnx checkout must be inspected to verify target names and its dependency options before finalizing the build.

### **9.5 CLI CMakeLists.txt**

```
add_executable(moonshine-cli
    src/main.cpp
    src/cli.cpp
    src/config.cpp
    src/manifest.cpp
    src/model_registry.cpp
    src/recognizer.cpp
    src/session.cpp
    src/statistics.cpp

    src/audio/audio_capture.cpp
    src/audio/audio_decoder.cpp
    src/audio/audio_mixer.cpp
    src/audio/audio_resampler.cpp
    src/audio/audio_segmenter.cpp

    src/inference/sherpa_recognizer.cpp
    src/inference/moonshine_adapter.cpp

    src/protocol/event.cpp
    src/protocol/command.cpp
    src/protocol/jsonl_reader.cpp
    src/protocol/jsonl_writer.cpp

    src/platform/platform.cpp
)

target_include_directories(
    moonshine-cli
    PRIVATE
    include
)

target_link_libraries(
    moonshine-cli
    PRIVATE
    sherpa-onnx-core
)

if(WIN32)
    target_compile_definitions(
        moonshine-cli
        PRIVATE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )
endif()

if(APPLE)
    target_link_libraries(
        moonshine-cli
        PRIVATE
        "-framework CoreFoundation"
        "-framework CoreAudio"
        "-framework AudioToolbox"
    )
endif()
```

The actual exported sherpa target must be confirmed against the pinned revision. Do not assume that every sherpa build exports the same CMake target name.

### **9.6 macOS Universal build**

Required architectures:

```
arm64
x86_64
```

Configure:

```
cmake -S . -B build/universal \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DBUILD_SHARED_LIBS=OFF \
  -DMOONSHINE_BUILD_TESTS=ON

cmake --build build/universal --config Release
```

Requirements:

- Both slices must be present in the final executable.
- Every linked static library must support both architectures.
- The minimum macOS deployment target must be consistent across dependencies.
- The final executable must be signed where required.
- The executable must be notarized as part of the distribution workflow if distributed outside a controlled development environment.

Verification:

```
file moonshine-cli
lipo -info moonshine-cli
otool -L moonshine-cli
```

The `otool` output must be reviewed for unexpected third-party dynamic dependencies.

Native operating-system libraries and frameworks are permitted.

### **9.7 Windows x64 build**

Use Visual Studio 2022 or a later supported MSVC toolchain.

```
cmake -S . -B build/windows-x64 `
  -A x64 `
  -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_SHARED_LIBS=OFF `
  -DMOONSHINE_BUILD_TESTS=ON

cmake --build build/windows-x64 --config Release
```

Requirements:

- `/MT` for Release.
- `/MTd` for Debug.
- Static ONNX Runtime linkage.
- Static sherpa-onnx linkage.
- No required third-party DLLs beside the executable.
- No dependency on an installed Python or Node.js runtime.

Verification:

```
dumpbin /DEPENDENTS moonshine-cli.exe
```

Windows system DLLs are permitted. Unexpected third-party runtime DLLs are not.

### **9.8 ONNX Runtime linkage**

The sherpa-onnx CMake configuration contains platform-specific ONNX Runtime selection logic.

With `BUILD_SHARED_LIBS=OFF`, the source selects static ONNX Runtime packages for the supported macOS Universal and Windows x64 configurations, provided the build does not select a GPU or DirectML configuration that changes the linkage strategy.

For this project:

- Use the bundled static ONNX Runtime dependency selected by the pinned sherpa build.
- Disable pre-installed ONNX Runtime discovery.
- Do not rely on `onnxruntime.dll` or `libonnxruntime.dylib`.
- Verify the final binary rather than trusting CMake configuration output.

### **9.9 Backend policy**

V1 should ship with CPU inference as its guaranteed baseline.

| Backend  | v1 policy             |
| -------- | --------------------- |
| CPU      | Required              |
| CoreML   | Optional experimental |
| CUDA     | Not included          |
| DirectML | Not included          |
| TensorRT | Not included          |

Do not make CoreML or CUDA mandatory for a successful release.

The `--backend auto` option must resolve to CPU in v1 unless a separately tested optional provider is explicitly enabled.

An explicitly requested unavailable provider must return `unsupported_backend`; it must not silently fall back to CPU.

### **9.10 Static-linkage verification**

Create `verify-static-linkage.sh`.

The release must fail if:

- sherpa-onnx is dynamically linked.
- ONNX Runtime is dynamically linked.
- miniaudio requires a separate runtime library.
- a third-party shared library is missing from the package.
- the executable depends on an unapproved library.

Keep an allowlist of permitted platform libraries.

Static linkage must be recorded in a build report:

```
{
  "executable": "moonshine-cli",
  "platform": "macos-universal",
  "architectures": ["arm64", "x86_64"],
  "sherpa_onnx": "static",
  "onnxruntime": "static",
  "audio": "static",
  "third_party_dynamic_dependencies": [],
  "verified": true
}
```

## **10. 4D component specification**

### **10.1 Component identity**

```
Moonshine.4dbase
```

Public namespace:

```
cs.Moonshine
```

Public class:

```
cs.Moonshine.Transcriber
```

The 4D component must remain a thin facade.

All model loading, audio processing, inference and protocol handling belong in the CLI.

### **10.2 Process architecture**

```
4D Application
    |
    +-- cs.Moonshine.Transcriber
            |
            +-- Session Manager
                    |
                    +-- 4D.SystemWorker
                            |
                            +-- moonshine-cli
                                    |
                                    +-- sherpa-onnx
                                    +-- ONNX Runtime
                                    +-- audio capture
                                    +-- VAD
                                    +-- inference
```

Mandatory rules:

1. One CLI process per active session.
2. One loaded recognizer per process.
3. One SystemWorker per session.
4. No HTTP server.
5. No TCP socket.
6. No shell wrappers.
7. No PATH-based executable lookup.
8. No transcript-file polling.
9. No inference inside 4D.
10. No blocking the main 4D process while waiting for recognition.

### **10.3 Resource resolution**

The component must resolve the executable from its own resources.

macOS:

```
Resources/bin/macOS/moonshine-cli
```

Windows:

```
Resources/bin/Windows/moonshine-cli.exe
```

Before launch, validate:

- Executable exists.
- Executable architecture matches the current platform.
- Executable version is supported.
- Executable is executable by the current user.
- Required model path exists.

The executable must be launched directly using the supported `4D.SystemWorker` process mechanism.

Do not construct a shell command string.

### **10.4 Construction**

```
var $transcriber : cs.Moonshine.Transcriber

$transcriber:=cs.Moonshine.Transcriber.new()
```

The constructor should accept an optional configuration object:

```
var $options : Object

$options:=New object
$options.model:="/Models/moonshine-v2-tiny-en"
$options.backend:="cpu"
$options.threads:=4

$transcriber:=cs.Moonshine.Transcriber.new($options)
```

Construction must not start microphone capture or load the model.

### **10.5 Public methods**

| Method           | Parameters                  | Return     | Contract                                                      |
| ---------------- | --------------------------- | ---------- | ------------------------------------------------------------- |
| `Start`          | options:Object              | Boolean    | Starts microphone session                                     |
| `Stop`           | None                        | Boolean    | Graceful stop                                                 |
| `Pause`          | None                        | Boolean    | Pauses capture                                                |
| `Resume`         | None                        | Boolean    | Resumes capture                                               |
| `Flush`          | None                        | Boolean    | Finalizes pending segment                                     |
| `IsRunning`      | None                        | Boolean    | True while session active                                     |
| `GetState`       | None                        | Object     | Current session state                                         |
| `GetStats`       | None                        | Object     | Runtime statistics                                            |
| `GetLastError`   | None                        | Object     | Last error                                                    |
| `GetModelInfo`   | None                        | Object     | Loaded model information                                      |
| `GetTranscript`  | None                        | Collection | Accumulated final transcripts                                 |
| `TranscribeFile` | path:String; options:Object | String     | Starts asynchronous file transcription and returns request ID |
| `CheckModel`     | path:String                 | Object     | Validates model                                               |
| `GetDevices`     | None                        | Collection | Lists audio input devices                                     |
| `GetVersion`     | None                        | Object     | Component and engine versions                                 |
| `Dispose`        | None                        | Boolean    | Releases all resources                                        |

### **10.6&#x20;**`Start(options)`

Example:

```
$options:=New object
$options.model:="/Models/moonshine-v2-tiny-en"
$options.language:="en"
$options.backend:="cpu"
$options.threads:=4
$options.vad:="energy"

$ok:=$transcriber.Start($options)
```

Supported options:

```
model
modelID
language
backend
threads
device
vad
vadThresholdDB
vadHangoverMS
preRollMS
minUtteranceMS
maxUtteranceMS
maxQueueMS
timestamps
statsIntervalMS
```

The method must:

1. Validate arguments.
2. Validate component state.
3. Resolve the executable.
4. Construct individual process arguments.
5. Create a SystemWorker.
6. Start the process.
7. Register output and error handlers.
8. Wait asynchronously for `ready`.
9. Update state to `listening`.

`Start()` must not return a successful running state before the CLI emits `ready`.

If startup fails, the method must report failure and expose the structured error.

### **10.7&#x20;**`Stop()`

`Stop()` sends:

```
{"cmd":"stop"}
```

It must not kill the process immediately.

It must allow:

- Pending audio to be finalized.
- Queued inference to finish.
- Final events to be received.
- The `stopped` event to arrive.
- The process to exit normally.

A configurable timeout may trigger forced process termination only after graceful shutdown fails.

### **10.8&#x20;**`Pause()`**&#x20;and&#x20;**`Resume()`

These methods map to the corresponding JSONL commands.

They must be idempotent where practical.

Calling `Pause()` on a stopped instance must return a clear state error rather than silently succeeding.

### **10.9&#x20;**`Flush()`

Sends:

```
{"cmd":"flush"}
```

The CLI must close the current segment and process it.

The method must not discard pending samples.

### **10.10&#x20;**`TranscribeFile(path; options)`

This method is asynchronous.

Example:

```
$requestID:=$transcriber.TranscribeFile(
    "/Audio/meeting.wav";
    New object("model"; "/Models/moonshine-v2-tiny-en")
)
```

The method:

1. Validates the file.
2. Allocates a request identifier.
3. Launches a one-shot CLI process.
4. Receives NDJSON events.
5. Delivers final transcript events through the callback interface.
6. Records the result.
7. Releases the worker.

It must not interfere with an active microphone session on the same `Transcriber` instance.

Use a separate request worker for file transcription or reject concurrent operation with a documented `busy` error. The recommended implementation is a separate request worker.

### **10.11&#x20;**`CheckModel(path)`

Returns:

```
{
  "valid": true,
  "loadable": true,
  "verified": false,
  "model": "moonshine-v2-tiny-en",
  "architecture": "moonshine-v2",
  "engine": "sherpa-onnx",
  "errors": [],
  "warnings": []
}
```

`verified` must only be true after the model passes the project's regression suite.

### **10.12&#x20;**`GetState()`

Example:

```
{
  "state": "listening",
  "running": true,
  "paused": false,
  "session": "550e8400-e29b-41d4-a716-446655440000",
  "model": "moonshine-v2-tiny-en",
  "backend": "cpu"
}
```

### **10.13&#x20;**`GetStats()`

Returns the latest statistics event converted into a 4D object.

The method must return cached values immediately. It must not synchronously wait for inference.

### **10.14&#x20;**`GetTranscript()`

Returns a collection of final transcript objects.

Each item contains:

```
{
  "id": "utt-000001",
  "text": "Hello, this is a transcription test.",
  "start": 1.2,
  "end": 3.8,
  "duration": 2.6,
  "language": "en",
  "isFinal": true
}
```

Times are represented in seconds in the 4D API, even though the wire protocol uses integer milliseconds.

Only committed final events belong in this collection.

### **10.15 Callback contracts**

Recommended callback properties:

```
$transcriber.onReady:=$onReady
$transcriber.onTranscript:=$onTranscript
$transcriber.onSpeechStart:=$onSpeechStart
$transcriber.onSpeechEnd:=$onSpeechEnd
$transcriber.onStatusChange:=$onStatus
$transcriber.onStats:=$onStats
$transcriber.onWarning:=$onWarning
$transcriber.onError:=$onError
$transcriber.onStopped:=$onStopped
```

Callback arguments are immutable event objects.

Example transcript callback:

```
Function ($event : Object)

    ALERT($event.text)
```

Callback rules:

- Preserve event order.
- Never invoke 4D callbacks directly from an unmanaged native thread.
- Marshal events through the SystemWorker callback mechanism.
- Isolate callback exceptions.
- Do not allow a callback failure to terminate the CLI process.
- Do not invoke callbacks after `Dispose()`.

### **10.16 State machine**

**Created**

**Starting**

**Listening**

**Paused**

**Listening**

**Processing**

**Listening**

**Stopping**

**Stopped**

Any unrecoverable startup or runtime failure transitions to Failed.

### **10.17 Multiple instances**

V1 supports:

- One active session per `Transcriber` instance.
- Multiple independent instances.
- Separate model loading per process.
- Independent callbacks and transcript collections.

The component must not implement a hidden global recognizer shared across instances.

Memory requirements must be considered before allowing several large models to load concurrently.

## **11. 4D/SystemWorker process management**

### **11.1 Process startup**

The process manager must:

1. Resolve the platform executable.
2. Validate its existence and version.
3. Resolve the model directory.
4. Build the argument array.
5. Launch the executable directly.
6. Attach stdout and stderr handlers.
7. Send control messages through stdin.
8. Monitor process termination.

Do not construct shell command strings. Each CLI argument must remain a distinct argument, particularly paths containing spaces, Unicode or special characters.

### **11.2 stdout parser**

The SystemWorker callback may receive arbitrary fragments.

For example:

```
{"protocol":1,"kind":"rea
```

followed by:

```
dy","seq":1,...}\n{"protocol":1,"kind":"status"
```

The parser must maintain a residual buffer.

Algorithm:

```
OnData(fragment):

    append fragment to residual

    while residual contains LF:

        extract first complete line

        remove line from residual

        validate UTF-8

        parse JSON

        validate protocol version

        validate sequence

        dispatch event
```

Requirements:

- Never assume one callback equals one JSON event.
- Handle multiple events in one callback.
- Handle incomplete events.
- Enforce the maximum frame size.
- Reject invalid protocol versions.
- Reject duplicated or out-of-order sequence numbers.
- Preserve event ordering.

### **11.3 stderr parser**

stderr is diagnostic only.

It must be collected separately from stdout.

A non-empty stderr stream does not indicate failure.

### **11.4 Process termination**

Unexpected termination must:

- Update the component state.
- Capture the process exit code.
- Preserve the last received error.
- Invoke `onError`.
- Release process resources.
- Prevent further commands to the terminated worker.

### **11.5 Graceful shutdown**

The component must implement two shutdown levels:

**Graceful**

```
{"cmd":"stop"}
```

Wait for `stopped` and normal process termination.

**Forced**

Terminate the process only after the configured graceful timeout expires.

Forced termination must be reported distinctly in the 4D state.

## **12. Audio processing requirements**

### **12.1 Canonical audio representation**

| Property    | Value                         |
| ----------- | ----------------------------- |
| Sample rate | 16,000 Hz                     |
| Channels    | 1                             |
| Sample type | float32                       |
| Range       | -1.0 to +1.0                  |
| Byte order  | Native internally             |
| Time base   | Session-relative sample clock |

### **12.2 Capture**

The audio capture implementation must support:

- Default microphone.
- Explicit device selection.
- Device enumeration.
- Device initialization failure.
- Permission denial.
- Device disconnection.
- Pause and resume.
- Graceful shutdown.

The capture callback must perform minimal work.

It must not:

- Allocate large buffers.
- Execute inference.
- Block waiting for a queue.
- Serialize JSON.
- Perform file I/O.

Audio must be copied into a preallocated ring buffer.

### **12.3 Resampling**

The input audio may have different sample rates.

The processing pipeline must:

1. Convert multichannel audio to mono.
2. Resample to 16 kHz.
3. Clamp and validate samples.
4. Track the original sample timeline.
5. Pass complete utterances to sherpa-onnx.

The resampler must not introduce unaccounted timing shifts.

### **12.4 VAD behavior**

The energy VAD implementation must support:

- Configurable threshold.
- Pre-roll.
- Hangover.
- Minimum utterance length.
- Maximum utterance length.
- Forced segmentation.

Energy VAD is not intended to replace a neural VAD for difficult acoustic environments.

A future VAD implementation may be introduced without changing the JSONL protocol.

### **12.5 Maximum utterance duration**

The default maximum is 20 seconds.

The implementation must enforce a hard memory limit.

For rapid speech without silence, it must split the audio into consecutive segments.

The segmenter must preserve sample continuity.

### **12.6 Long-form transcription**

For file transcription, the component must not attempt to decode an entire multi-hour recording as a single utterance.

It must use bounded segmentation.

Every segment must retain its original absolute start and end time.

The final transcript collection must preserve chronological order.

## **13. Testing specification**

Testing must cover the CLI independently of 4D, followed by integration testing inside 4D.

### **13.1 Unit tests**

| Test ID | Test                     | Expected result                   |
| ------- | ------------------------ | --------------------------------- |
| UT-001  | Manifest parsing         | Valid manifest accepted           |
| UT-002  | Invalid JSON             | Rejected                          |
| UT-003  | Unknown schema version   | Rejected                          |
| UT-004  | Missing encoder          | Rejected                          |
| UT-005  | Missing decoder          | Rejected                          |
| UT-006  | Missing tokens           | Rejected                          |
| UT-007  | Checksum mismatch        | Rejected                          |
| UT-008  | Path traversal           | Rejected                          |
| UT-009  | Unsupported architecture | Rejected                          |
| UT-010  | Invalid audio samples    | Rejected                          |
| UT-011  | NaN audio samples        | Rejected                          |
| UT-012  | Empty audio              | Rejected or handled as documented |
| UT-013  | VAD onset                | Correct onset                     |
| UT-014  | VAD hangover             | Correct closure                   |
| UT-015  | Pre-roll                 | Preserved                         |
| UT-016  | Maximum utterance        | Forced boundary                   |
| UT-017  | Sample continuity        | No duplication or loss            |
| UT-018  | Statistics               | Correct calculation               |

### **13.2 Protocol tests**

| Test ID | Test                        | Expected result   |
| ------- | --------------------------- | ----------------- |
| PT-001  | Valid ready event           | Accepted          |
| PT-002  | Invalid protocol version    | Rejected          |
| PT-003  | Missing sequence            | Rejected          |
| PT-004  | Duplicate sequence          | Rejected          |
| PT-005  | Out-of-order sequence       | Rejected          |
| PT-006  | Partial JSON line           | Buffered          |
| PT-007  | Multiple events in one read | All parsed        |
| PT-008  | Invalid UTF-8               | Rejected          |
| PT-009  | Oversized event             | Rejected          |
| PT-010  | Unknown event kind          | Safely handled    |
| PT-011  | Unicode transcript          | Preserved         |
| PT-012  | Malformed command           | Structured error  |
| PT-013  | Repeated stop               | Idempotent        |
| PT-014  | EOF                         | Graceful shutdown |

### **13.3 Model tests**

Each supported model must pass:

- Manifest validation.
- Checksum validation.
- Recognizer initialization.
- Short speech recognition.
- Long speech recognition.
- Silence recognition.
- Clipped audio.
- Different recording levels.
- Different sampling rates.
- Unicode text output.
- Repeated inference.
- Model shutdown and reload.

Use fixed audio fixtures and record the expected transcript or acceptable recognition metrics.

Do not make exact transcript matching mandatory for every noisy audio fixture. Use CER and WER thresholds where appropriate.

### **13.4 Audio tests**

Required fixtures:

```
tests/fixtures/audio/
    silence.wav
    short-english.wav
    normal-english.wav
    long-english.wav
    rapid-english.wav
    noisy-english.wav
    clipped-english.wav
    low-volume-english.wav
    stereo-english.wav
    44100hz-english.wav
    48000hz-english.wav
    unicode-filename.wav
```

Additional language fixtures should be added for every model advertised as supported.

Japanese deserves its own test suite if Japanese model artifacts are included.

Japanese evaluation must include CER, not just WER.

### **13.5 CLI integration tests**

| Test ID | Test                           | Expected result             |
| ------- | ------------------------------ | --------------------------- |
| CLI-001 | `--help`                       | Exit 0                      |
| CLI-002 | `--version`                    | Correct version             |
| CLI-003 | `devices`                      | Valid device JSON           |
| CLI-004 | `backends`                     | CPU listed                  |
| CLI-005 | `models list`                  | Registry returned           |
| CLI-006 | `models validate`              | Correct validation          |
| CLI-007 | `check`                        | Model loads                 |
| CLI-008 | `transcribe`                   | Final event emitted         |
| CLI-009 | `serve`                        | Ready event emitted         |
| CLI-010 | Pause/resume                   | Correct state               |
| CLI-011 | Flush                          | Pending utterance finalized |
| CLI-012 | Stop                           | Stopped event emitted       |
| CLI-013 | Invalid model                  | Exit 3                      |
| CLI-014 | Invalid backend                | Exit 8                      |
| CLI-015 | Missing device                 | Exit 4                      |
| CLI-016 | Permission denied              | Exit 4                      |
| CLI-017 | Invalid command                | Protocol error              |
| CLI-018 | Unicode paths                  | Successful operation        |
| CLI-019 | Paths with spaces              | Successful operation        |
| CLI-020 | Unexpected process termination | Correct failure handling    |

### **13.6 4D integration tests**

| Test ID | Test                  | Expected result            |
| ------- | --------------------- | -------------------------- |
| 4D-001  | Construct Transcriber | Instance created           |
| 4D-002  | Start                 | Ready callback             |
| 4D-003  | Transcript            | Correct callback           |
| 4D-004  | Pause                 | State paused               |
| 4D-005  | Resume                | State listening            |
| 4D-006  | Flush                 | Final delivered            |
| 4D-007  | Stop                  | Stopped callback           |
| 4D-008  | Restart               | New session                |
| 4D-009  | GetState              | Correct state              |
| 4D-010  | GetStats              | Correct statistics         |
| 4D-011  | GetTranscript         | Final collection           |
| 4D-012  | CheckModel            | Correct validation         |
| 4D-013  | TranscribeFile        | Async result               |
| 4D-014  | Multiple instances    | Independent sessions       |
| 4D-015  | Callback exception    | Worker remains operational |
| 4D-016  | Dispose               | Resources released         |
| 4D-017  | Application shutdown  | No orphan processes        |
| 4D-018  | Unexpected CLI exit   | Error callback             |
| 4D-019  | Unicode transcript    | Correct 4D string          |
| 4D-020  | Large transcript      | No buffer overflow         |

### **13.7 Static-linkage tests**

Release builds must pass:

**macOS**

- Verify arm64 slice.
- Verify x86_64 slice.
- Verify universal executable.
- Verify no unexpected third-party dylib dependencies.
- Verify signing and notarization.

**Windows**

- Verify x64 architecture.
- Verify static CRT.
- Verify no third-party runtime DLL dependency.
- Verify no missing system dependencies.

### **13.8 Performance tests**

Record the following metrics:

| Metric       | Description                                   |
| ------------ | --------------------------------------------- |
| Cold start   | Process startup time                          |
| Model load   | Recognizer initialization                     |
| First result | Startup to first final                        |
| RTF          | Inference time / audio duration               |
| CPU          | Average and peak utilization                  |
| Memory       | Resident set size                             |
| Queue depth  | Pending audio segments                        |
| Reliability  | Failed segments per session                   |
| Throughput   | Audio seconds processed per wall-clock second |

Use the same audio fixtures and model revision across all benchmarks.

Benchmark both Apple Silicon and Intel macOS separately.

Do not compare Tiny and Small without reporting their respective model sizes, quantization and model revisions.

## **14. Acceptance criteria and release gates**

The project is not ready for release merely because the executable recognizes a WAV file.

The following gates are mandatory.

**Gate 1 — Model compatibility**

Required before implementation freeze

- Exact Moonshine v2 ONNX artifacts identified.
- Encoder and merged decoder validated.
- Token file validated.
- License verified.
- Sherpa-onnx C++ inference confirmed.
- Regression audio fixture passes.

**Gate 2 — Native CLI**

- C++17 implementation complete.
- Offline transcription works.
- Continuous microphone capture works.
- VAD segmentation works.
- NDJSON protocol passes.
- Graceful shutdown works.

**Gate 3 — Binary distribution**

- macOS Universal build.
- Windows x64 build.
- Static sherpa-onnx.
- Static ONNX Runtime.
- Dependency audit passes.
- Model weights excluded from component ZIP.

**Gate 4 — 4D component**

- Public API implemented.
- SystemWorker lifecycle implemented.
- Event parser validated.
- Callbacks delivered safely.
- Multiple instances tested.
- No orphan processes.

**Gate 5 — Release**

- Documentation complete.
- Licenses included.
- Build reproducibility verified.
- Acceptance tests pass on both platforms.
- Release archives inspected.

A release cannot claim native streaming, word timestamps, diarization or multilingual automatic language identification unless the actual selected adapter has implemented and passed tests for those capabilities.

## **15. Build and release pipeline**

### **15.1 Release artifacts**

Produce:

```
Moonshine-1.0.0-macOS-Universal.zip
Moonshine-1.0.0-Windows-x64.zip
Moonshine-1.0.0-Source.zip
```

Component contents:

```
Moonshine.4dbase/
    manifest.json
    Classes/
    Resources/
        bin/
            macOS/
                moonshine-cli
            Windows/
                moonshine-cli.exe
        models/
            registry.json
        licenses/
            LICENSE
            THIRD_PARTY_NOTICES
```

The model files are not included.

### **15.2 Release metadata**

Every release must record:

```
{
  "component_version": "1.0.0",
  "cli_version": "1.0.0",
  "protocol_version": 1,
  "compiler": "record-exact-version",
  "cmake": "record-exact-version",
  "sherpa_onnx_commit": "record-exact-sha",
  "onnxruntime_version": "record-exact-version",
  "model_registry_version": 1,
  "build_date": "YYYY-MM-DD",
  "platform": "macos-universal"
}
```

### **15.3 CI matrix**

| Build   | Architecture | Required |
| ------- | ------------ | -------- |
| macOS   | arm64        | Yes      |
| macOS   | x86_64       | Yes      |
| macOS   | Universal    | Yes      |
| Windows | x64          | Yes      |

CI must run:

1. Configure.
2. Build.
3. Unit tests.
4. Protocol tests.
5. Model validation.
6. Audio integration tests.
7. Static-linkage verification.
8. Packaging.
9. Archive inspection.

A model download may be required for CI model tests, but it must use pinned artifacts and checksums. It must not become a runtime requirement for the distributed component.

## **16. Implementation milestones**

The recommended implementation order is deliberately incremental.

| Milestone | Deliverable             | Completion condition                      |
| --------- | ----------------------- | ----------------------------------------- |
| M0        | sherpa-onnx model proof | Actual v2 model loads in C++              |
| M1        | Minimal recognizer      | WAV to transcript                         |
| M2        | Model registry          | Manifest and checksum validation          |
| M3        | CLI                     | Stable command interface                  |
| M4        | JSONL protocol          | Complete event and command implementation |
| M5        | Audio capture           | Cross-platform microphone                 |
| M6        | VAD                     | Continuous utterance segmentation         |
| M7        | Session management      | Queue, pause, resume, flush, stop         |
| M8        | Static builds           | macOS Universal and Windows x64           |
| M9        | 4D component            | SystemWorker integration                  |
| M10       | Acceptance              | All release tests pass                    |

**M0 is a hard dependency for the rest of the project.**

The developer should first create a small C++ executable using the pinned sherpa-onnx headers, load an actual Moonshine v2 model, process a WAV fixture and output the recognized text.

This eliminates the biggest technical risk before spending time on the 4D component or audio capture.

## **17. Upstream implementation references**

These are the primary source files developers should consult when implementing the specification.

**Moonshine v2 upstream**

[moonshine-ai/moonshine-v2](https://github.com/moonshine-ai/moonshine-v2?utm_source=chatgpt.com)

Model architecture, original streaming capabilities, language support and licensing.

**sherpa-onnx**

[k2-fsa/sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx?utm_source=chatgpt.com)

Native inference engine and build system.

**Moonshine v2 C++ configuration**

[offline-moonshine-model-config.h](https://github.com/k2-fsa/sherpa-onnx/blob/master/sherpa-onnx/csrc/offline-moonshine-model-config.h?utm_source=chatgpt.com)

Exact model configuration fields.

**Offline recognizer**

[offline-recognizer.h](https://github.com/k2-fsa/sherpa-onnx/blob/master/sherpa-onnx/csrc/offline-recognizer.h?utm_source=chatgpt.com)

Recognizer constructors, streams and decode methods.

**Offline stream**

[offline-stream.h](https://github.com/k2-fsa/sherpa-onnx/blob/master/sherpa-onnx/csrc/offline-stream.h?utm_source=chatgpt.com)

Waveform submission and recognition results.

**Moonshine v2 Rust example**

[moonshine_v2.rs](https://github.com/k2-fsa/sherpa-onnx/blob/master/rust-api-examples/examples/moonshine_v2.rs?utm_source=chatgpt.com)

Independent reference for the three-file model configuration and offline inference lifecycle.

**sherpa-onnx CMake**

[CMakeLists.txt](https://github.com/k2-fsa/sherpa-onnx/blob/master/CMakeLists.txt?utm_source=chatgpt.com)

Static build options and dependency configuration.

**Transcribepsy2**

[DESIGN.md](https://github.com/miyako/Transcribepsy2/blob/main/DESIGN.md?utm_source=chatgpt.com)

Process management and 4D component conventions.

**Parakeet**

[DESIGN.md](https://github.com/miyako/Parakeet/blob/main/DESIGN.md?utm_source=chatgpt.com)

CLI vocabulary, model registry, NDJSON protocol and 4D API conventions.

## **18. Final engineering decisions**

The following decisions should be considered frozen for v1:

| Area               | Decision                |
| ------------------ | ----------------------- |
| Component          | `Moonshine.4dbase`      |
| Namespace          | `cs.Moonshine`          |
| Public class       | `Transcriber`           |
| Executable         | `moonshine-cli`         |
| Implementation     | C++17                   |
| Engine             | sherpa-onnx             |
| Model API          | `OfflineRecognizer`     |
| Model family       | Moonshine v2 only       |
| Audio              | 16 kHz mono float32     |
| Live capture       | Yes                     |
| Live inference     | Complete-utterance only |
| VAD                | Energy-based            |
| Partial results    | No                      |
| Word timestamps    | No                      |
| Diarization        | No                      |
| IPC                | NDJSON                  |
| Process manager    | `4D.SystemWorker`       |
| macOS              | Universal               |
| Windows            | x64                     |
| Inference baseline | CPU                     |
| Linking            | Static where supported  |
| Model distribution | Separate                |
| Network dependency | None at runtime         |
| Python dependency  | None                    |

### **One important future-proofing decision**

I recommend retaining the `IRecognizer` abstraction rather than exposing sherpa-onnx types throughout the application.

That creates a clean opportunity for a future second adapter:

```
Moonshine
    |
    +-- sherpa-onnx adapter
    |      OfflineRecognizer
    |      VAD utterances
    |      CPU
    |
    +-- Moonshine native adapter (future)
           Moonshine C++ core
           Incremental decoding
           Cached encoder/decoder state
           Native partial results
```

Both could implement the same higher-level `Transcriber` API, while the `ready` event reports the actual capabilities.

That is preferable to changing the public 4D interface when you eventually want to compare offline throughput against genuine low-latency streaming.

**My implementation priority:** prove the C++ sherpa-onnx Moonshine v2 model load first, then build the CLI and protocol, then integrate 4D. This minimizes the risk of building a complete component around a model artifact or runtime combination that has not yet been validated.