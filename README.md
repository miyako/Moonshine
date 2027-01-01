# Moonshine — offline speech to text for 4D

`Moonshine` is a 4D component that turns audio into text with the
[Moonshine](https://github.com/usefulsensors/moonshine) speech model, entirely on
the machine that runs 4D. There is no cloud call, no account and no 4D plug-in to
install.

It is a thin, honest wrapper around a native executable:

```text
4D process ── cs.Moonshine.Transcriber ── 4D.SystemWorker ── moonshine-cli
                                                             ├─ sherpa-onnx 2.0.4
                                                             └─ Moonshine v2 (ONNX)
```

Your code stays in 4D. The bundled `moonshine-cli` decodes the audio and runs the
inference, and answers on a line-delimited JSON protocol that the component parses
for you.

## What you get

* **File transcription** — point it at a WAV file and get text with segment
  timestamps, language and statistics (`realTimeFactor`, inference milliseconds,
  dropped samples).
* **Microphone sessions** — `serve` mode with pause/resume/flush, so a long
  recording can be cut into utterances while it is being captured.
* **Model checks** — validate a model directory before a long recording instead of
  failing halfway through.
* **Bounded failures** — every method returns a structured error (`code`,
  `message`, `details`) instead of raising a 4D runtime error inside your form.
* **Static binaries** — universal macOS and Windows x64/arm64 builds ship inside
  the component; nothing is downloaded at runtime.

## Requirements

| Item | Requirement |
| --- | --- |
| 4D | 20.7 or later (developed with `tool4d` 20.7, build 101905) |
| Platform | macOS 11+ (universal: arm64 + x86_64) or Windows x64/arm64 |
| Model | a Moonshine v2 model directory — models are **not** bundled |
| Audio | PCM WAV; the CLI resamples internally, so 24 kHz files are fine |

## Install

**Dependency manager** — in the 4D IDE open *Dependencies* and add `Moonshine`
version `1.0.0` from this repository.

**Manual** — copy `Moonshine.4dbase` into your project's `Components/` folder (or
unzip it next to your `.4DProject`). Merged applications and the server runtime
need the same folder.

Either way the classes appear under the component namespace:

```4d
var $transcriber : cs.Moonshine.Transcriber
$transcriber:=cs.Moonshine.Transcriber.new()
```

## Transcribe a file

```4d
var $t : cs.Moonshine.Transcriber
var $text; $error : Text
var $check; $stats : Object

$t:=cs.Moonshine.Transcriber.new()

$check:=$t.CheckModel("/Models/moonshine-v2-tiny-en")
If (Not($check.ok))
    $error:=$check.error.message            // the directory is unusable
Else
    $request:=$t.TranscribeFile("/Audio/interview.wav"; \
        New object("model"; "/Models/moonshine-v2-tiny-en"))
    If ($request#"")
        If ($t.WaitForFile(300000))         // up to five minutes
            $text:=$t.GetTranscript()[0].text
            $stats:=$t.GetStats()           // realTimeFactor, audioSeconds…
        Else
            $error:=$t.GetLastError().message
        End if
    Else
        $error:=$t.GetLastError().message   // file missing, busy, model missing…
    End if
End if

$t.Dispose()
```

For the sample shipped with the test model the result is:

```text
Ask not what your country can do for you. Ask what you can do for your country.
```

Transcript items use **seconds**, even though the wire protocol uses milliseconds:

```json
{"id":"utt-000001","text":"…","start":0,"end":3.845,"duration":3.845,"language":"en","isFinal":true}
```

`TranscribeFile` refuses rather than queues: it returns `""` and records why in
`GetLastError()` (`file_missing`, `busy`, `invalid_arguments`, `missing_executable`,
`unsupported_architecture`, …). `WaitForFile` returns `False` for a timeout *and*
for a run that ended in failure — `GetState().fileState` tells you which
(`running`, `stopped`, `failed`), and `GetLastError().code` carries the CLI's own
cause (for example `audio_decode_failed` for a file that is not audio at all).

## Microphone sessions

```4d
$t:=cs.Moonshine.Transcriber.new()
If ($t.Start(New object("model"; "/Models/moonshine-v2-tiny-en"; "vad"; True)))
    // … the user speaks …
    $t.Flush()                             // close the pending utterance
    $t.Stop()                              // drain the CLI, then terminate
End if
```

| Method | Meaning |
| --- | --- |
| `Start(options)` | launches the capture process; `True` when it started |
| `Pause()` / `Resume()` | idempotent capture control |
| `Flush()` | finalize the utterance currently being collected |
| `Stop()` | `{"type":"stop"}`, drain, terminate; `True` when it stopped cleanly |
| `IsRunning()` | `True` between a successful `Start` and `Stop` |
| `terminate()` | stop every CLI process this component started (call it from `On Exit`) |

### When callbacks fire

4D dispatches `4D.SystemWorker` output only while the creating process blocks in
`$worker.wait()`. The component therefore reads the whole CLI conversation when a
run ends:

| Kind | Delivered during |
| --- | --- |
| `onTranscript`, `onStats`, `onFileDone`, `onSpeechStart`, `onSpeechEnd` | `WaitForFile()` |
| `onReady`, `onStatusChange`, `onWarning`, `onError`, `onStopped` | `Stop()` |

A callback never fires while your method is doing something else. For a long
recording, either wait with a generous timeout and read the collected transcript,
or split the audio yourself. The component does not pretend to stream partial text
into a form — that would need a 4D worker process that keeps itself blocked on the
CLI, which is a deliberate design decision rather than an accident.

## Models

A model directory must contain the ONNX graphs, the token table and a JSON
manifest:

```text
moonshine-v2-tiny-en/
├── model.json                 manifest: architecture, sample rate, file hashes
├── encoder_model.ort          13 MB (quantized)
├── decoder_model_merged.ort   30 MB (quantized)
└── tokens.txt                 token table
```

Fetch a pinned model from Hugging Face (SHA256 verified, manifest written for you):

```sh
python3 scripts/fetch_model.py --list
python3 scripts/fetch_model.py --model moonshine-v2-tiny-en --output /Models
```

`moonshine-v2-tiny-en` is the model used by the tests; `moonshine-v2-base-en` is
larger, slower and more accurate. Both are MIT licensed
([upstream licence](https://github.com/usefulsensors/moonshine/blob/main/LICENSE)).
The CLI never downloads models by itself: `CheckModel`, `models validate` and
`models info` only read what is on disk.

## API at a glance

| Method | Returns |
| --- | --- |
| `new(options)` | instance; options: `target`, `model`, `backend`, `timeoutSeconds` |
| `CheckModel(path)` | `{valid; loadable; verified; model; architecture; engine; errors; warnings}` |
| `GetModelInfo(path)` | manifest of a model directory |
| `GetDevices()` | capture devices reported by the CLI |
| `GetVersion()` | component, CLI and engine versions |
| `TranscribeFile(path; options)` | request identifier |
| `WaitForFile(timeoutMS)` | Boolean |
| `GetTranscript()` | Collection of final segments |
| `GetStats()` | latest statistics event |
| `GetState()` | `{state; running; paused; session; model; backend; fileState; request; compiled}` |
| `GetLastError()` | structured error of the latest job (`{}` when none) |
| `Dispose()` | release this instance |

Full contract: [Transcriber documentation](component/Moonshine/Documentation/Classes/Transcriber.md).

`Start` options are forwarded to the CLI: `model`, `language`, `backend`,
`threads`, `device`, `vad`, `vadThresholdDB`, `vadHangoverMS`, `preRollMS`,
`minUtteranceMS`, `maxUtteranceMS`, `maxQueueMS`, `statsIntervalMS`.

## The bundled CLI

You normally use the class, but the executable is usable on its own — it is what
the tests run directly:

| Invocation | Result |
| --- | --- |
| `moonshine-cli --version` | 0 / `{"protocol":1,"version":"21.0.0"}` + LF / empty |
| `moonshine-cli transcribe --model DIR --input FILE [--format jsonl\|json\|text]` | 0 / protocol events / diagnostics |
| `moonshine-cli serve --model DIR` | 0 / events on stdout, commands on stdin |
| `moonshine-cli check --model DIR` | 0 / validation document |
| `moonshine-cli models list` / `info --model DIR` / `validate --model DIR` | 0 / manifest |
| `moonshine-cli devices`, `permission [--request]`, `backends`, `doctor` | 0 / capability report |

Exit codes: `0` success, `1` internal error, `2` invalid arguments, `3` model
error, `4` audio error, `5` device/backend error, `6` permission error, `7`
cancelled. Data goes to stdout; fatal errors are written to stderr as one protocol
envelope, which the component reads back into `GetLastError()`.

`serve` accepts `{"type":"pause"}`, `{"type":"resume"}`, `{"type":"flush"}`,
`{"type":"stop"}` and `{"type":"get_stats"}` on stdin.

## Build from source

Prerequisites: CMake 3.24+, a C++17 compiler (Apple clang or MSVC), Python 3.9+.

```sh
# native CLI, static linkage, sherpa-onnx pinned to 4d40f91e…
python3 scripts/build_cli.py --root . --target macos-arm64
python3 scripts/build_cli.py --root . --target macos-x64
python3 scripts/build_cli.py --root . --target windows-x64

# universal macOS binary + Windows resources inside the component
python3 scripts/ci_config.py assemble --root .

# real 4D checks (free, headless, no licence)
python3 scripts/ci_config.py download-tool4d --root .
python3 scripts/test_4d.py --root . --tool4d .tools/tool4d.app/Contents/MacOS/tool4d
python3 scripts/compile_component.py --root . --tool4d .tools/tool4d.app/Contents/MacOS/tool4d
python3 scripts/package_component.py --root . --repository miyako/Moonshine --tag 1.0.0 --unpack-test
```

One-command local acceptance, including the compiled-package host test:

```sh
python3 scripts/accept_local.py --root . --repository miyako/Moonshine \
  --tool4d .tools/tool4d.app/Contents/MacOS/tool4d
```

Evidence lands in `build/acceptance.json`; a successful pack produces
`dist/Moonshine.zip`. A local Apple Silicon run is `result:"partial"`,
`release_ready:false`: it never proves Intel or Windows 4D loading.

Test suites:

```sh
python3 -m unittest discover -s tests -v

MOONSHINE_MODEL=/Models/moonshine-v2-tiny-en \
MOONSHINE_AUDIO=/Models/moonshine-v2-tiny-en/test-0.wav \
  python3 scripts/test_4d.py --root . --tool4d .tools/tool4d.app/Contents/MacOS/tool4d
```

The 4D host fixture (`tests/host/`) is a real project: it loads the component from
`Components/`, transcribes a real WAV, checks the transcript text and statistics,
and asserts the negative paths (missing model, missing audio, undecodable audio,
unsupported target, missing executable, launch failure, NUL arguments, wrong
argument types, …).

## Releases

| Asset | Content |
| --- | --- |
| `moonshine-cli-macos-universal.zip` | signed and notarized universal CLI |
| `moonshine-cli-windows-x64.zip` | signed CLI (Authenticode) |
| `moonshine-cli-windows-arm64.zip` | signed CLI (Authenticode) |
| `Moonshine.zip` | the 4D component, both CLI platforms inside `Resources/bin/` |

CLI assets come from `.github/workflows/cli.yml`; the component release from
`.github/workflows/build.yml`. macOS signing/notarization uses
`APPLE_DEVELOPER_ID_CERTIFICATE`, `APPLE_DEVELOPER_ID_CERTIFICATE_PASSWORD`,
`KEYCHAIN_PASSWORD`, `NOTARYTOOL_APPLE_ID`, `NOTARYTOOL_TEAM_ID` and
`NOTARYTOOL_PASSWORD`; Windows signing uses the central service described in
[4d-windows-signing](https://github.com/miyako/4d-windows-signing).

## Versioning

Component versions and tags are **prefix-free SemVer**: `0.1.0`, not `v0.1.0`.
*Build* bumps and synchronizes the source metadata (`template.json`,
`package.json`, the CLI version header, class docs, the host fixture and the
version contracts), derives the stable version from the prepared source and creates
the tag at the accepted commit.

Prefix-free tags are what the Dependency manager resolves, for example:

```json
"dependencies": {"Moonshine": {"github": "miyako/Moonshine", "tag": "0.1.0"}}
```

The [Follow 4D version](https://blog.4d.com/follow-4d-version-a-smarter-way-to-manage-your-dependencies/)
host-aligned rule is a separate, deliberate choice — LTS `x.y.p` (`20.2.3` for the
4D 20.2 line) and R-release `xRy.p` (e.g. `20R3.2`). An ordinary component version
such as `0.1.0` does not activate or imply Follow4D compatibility, and this
pipeline emits only prefix-free SemVer tags.

## Maintainer setup

Repository workflow contract, validated before any build:

```sh
python3 -m pip install -r tooling/requirements-workflow.txt
python3 scripts/workflow_contract.py --root .                                  # offline
python3 scripts/workflow_contract.py --root . --repository miyako/Moonshine     # + gh metadata
```

It requires the combined **Build** and **CI** release workflows,
the Windows signing canary, the declared release-adjacent CLI workflow, the
configuration in `workflow-contract.json`, matching default-branch blob hashes and
the six repository secret *names*.

macOS release credentials are a user-owned task: follow the
[user-owned credential setup and reuse guide](AGENTS.md#user-owned-credential-setup-and-reuse)
and its [user-run helper](scripts/set-release-secrets.sh). Values are never copied
between repositories and never handled by the agent. Windows signing is performed
by the central service pinned in the canary workflow; that repository must be in
the signer's allowlist before a signed Windows asset can be produced.

## Limitations

* Recognition needs a model on disk; the component ships none.
* One file request per instance at a time, one capture session per instance;
  separate instances are independent.
* Callbacks are delivered at the end of a run, not live (see above).
* `tool4d` acceptance proves the component loads and transcribes headlessly. It
  does not prove IDE or Server installation, Intel execution or Windows execution —
  those stay `not_run` until they are actually executed on that platform.
* CPU only. GPU and DirectML backends are compiled out of the distributed binaries.

## Documentation

* [Website: features, tutorial and docs](https://miyako.github.io/Moonshine/).
* [DESIGN.md](DESIGN.md) — product and protocol design of the CLI and component.
* [AGENTS.md](AGENTS.md) — the implementation/acceptance playbook used to build and
  release this repository.
* [Class reference](component/Moonshine/Documentation/Classes/Transcriber.md).
* [`.github/skills/4d-cli-component/SKILL.md`](.github/skills/4d-cli-component/SKILL.md)
  — the reusable skill for building this kind of component.

## Licences

The component code in this repository is MIT ([LICENSE](LICENSE)). The bundled
executable statically links sherpa-onnx (Apache-2.0), ONNX Runtime (MIT), Kaldi
native code (Apache-2.0) and the Moonshine model (MIT). Redistribution notices are
collected in
[`component/Moonshine/Resources/licenses/`](component/Moonshine/Resources/licenses/).
Models are downloaded by you and keep their own upstream licence.


## Component package layout and releases

The authoritative component version is stored in the root `Info.plist` and is
synchronized with `package.json`, `template.json`, CLI metadata, documentation
and host contracts. Release archives contain `<repository>.4dbase/Contents/`
with `Contents/Info.plist` and the component resources under `Contents/`.

For tool4d 20.8 host acceptance only, `scripts/test_4d.py` stages a temporary
exact-byte runtime view with the archived `.4DZ`, `Resources`, and `Libraries`
adjacent to one another. This view is test-only and is never substituted for the
strict `Contents/`-based release ZIP.

Run **Build** on `main` with the optional semantic `mode` input (patch is the
default). One dispatch bumps and synchronizes the plist and other version
surfaces, commits the prepared source, validates that exact commit, and uses
the bumped version as the prefix-free tag. The former standalone version-bump
workflow is no longer used. Existing tags, releases and signing policy entries
are not rewritten.
