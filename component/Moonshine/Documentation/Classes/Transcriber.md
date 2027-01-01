# cs.Moonshine.Transcriber

Offline speech-to-text for 4D. `cs.Moonshine.Transcriber` runs the bundled
`moonshine-cli` executable as a separate process and speaks its line-delimited
JSON protocol. No model is loaded, no audio is decoded and no inference runs
inside 4D.

```4d
var $transcriber : cs.Moonshine.Transcriber
var $text : Text

$transcriber:=cs.Moonshine.Transcriber.new()

$case:=$transcriber.CheckModel("/Models/moonshine-v2-tiny-en")
var $request : Text
$request:=$transcriber.TranscribeFile("/Audio/meeting.wav"; \
    New object("model"; "/Models/moonshine-v2-tiny-en"))
If ($transcriber.WaitForFile(120000))
    var $transcripts : Collection
    $transcripts:=$transcriber.GetTranscript()
    $text:=$transcripts[0].text
Else
    ALERT($transcriber.GetLastError().message)
End if
$transcriber.Dispose()
```

## Constructor

`cs.Moonshine.Transcriber.new(options : Object)`

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `target` | Text | platform default | `"macOS-universal"` or `"Windows-x64"`; anything else fails with `unsupported_architecture` |
| `model` | Text | none | default model directory |
| `backend` | Text | `"cpu"` | inference backend; only `cpu` is available |
| `timeoutSeconds` | Real | `30` | process timeout used for one-shot calls and session shutdown |

Construction never launches a process, loads a model or starts audio capture.

## Model directory

A model directory contains `model.json`, `encoder_model.ort`,
`decoder_model_merged.ort` and `tokens.txt` (Moonshine v2, quantized). The
component validates it through `CheckModel`; the models are not bundled.

## One-shot methods

The bundled CLI reports its identity as one protocol line, which
`GetVersion()` returns unchanged (plus `component` and `class`):

```json
{"protocol":1,"version":"21.0.0","name":"moonshine-cli","engine":"sherpa-onnx","engineVersion":"2.0.4"}
```

| Method | Returns | Notes |
| --- | --- | --- |
| `GetVersion()` | Object | component, CLI and engine versions |
| `CheckModel(path : Text)` | Object | `{valid; loadable; verified; model; architecture; engine; errors; warnings}`; a rejected model is still a successful check (`ok:True`) |
| `GetModelInfo(path : Text)` | Object | manifest of a model directory |
| `GetDevices()` | Object | audio input devices reported by the CLI |
| `TranscribeFile(path; options)` | Text | request identifier; starts an independent worker; `""` when the request was refused |
| `WaitForFile(timeoutMS : Integer)` | Boolean | bounded wait; `True` only when the run finished cleanly |
| `GetTranscript()` | Collection | committed final segments |
| `GetStats()` | Object | latest statistics event |
| `GetLastError()` | Object | structured error of the most recent job (`{}` when none) |
| `GetState()` | Object | `{state; running; paused; session; model; backend; fileState; request; compiled}` |

`TranscribeFile` never disturbs a microphone session: the file request always
uses its own worker. Only one file request runs at a time (`busy`). A refused
request returns `""` and records why in `GetLastError()`.

`WaitForFile` returns `False` both for a timeout and for a run that ended in
failure; `GetState().fileState` distinguishes `running`, `stopped` and `failed`,
and `GetLastError()` then carries the CLI's own cause (for example
`audio_decode_failed`).

Transcript items use seconds, even though the wire protocol uses milliseconds:

```json
{"id": "utt-000001", "text": "…", "start": 0, "end": 3.845, "duration": 3.845, "language": "en", "isFinal": true}
```

## Microphone session

| Method | Returns | Contract |
| --- | --- | --- |
| `Start(options)` | Boolean | launches the CLI capture process; `True` when the process started |
| `Stop()` | Boolean | sends `{"type":"stop"}`, drains the CLI conversation, then terminates; `True` when the session stopped cleanly |
| `Pause()` / `Resume()` | Boolean | idempotent capture control |
| `Flush()` | Boolean | finalizes the pending segment |
| `IsRunning()` | Boolean | `True` between `ready` and `stopped` |
| `Dispose()` | Boolean | terminates every worker this instance started |

`Start` options are forwarded to the CLI: `model`, `language`, `backend`,
`threads`, `device`, `vad`, `vadThresholdDB`, `vadHangoverMS`, `preRollMS`,
`minUtteranceMS`, `maxUtteranceMS`, `maxQueueMS`, `statsIntervalMS`.

One active session per instance. Several instances are independent, and each
one owns its own CLI process and model.

## Callbacks

Assign a `4D.Function` to receive immutable event objects. A callback that
throws is isolated and never terminates the CLI process.

`onReady`, `onTranscript`, `onSpeechStart`, `onSpeechEnd`, `onStatusChange`,
`onStats`, `onWarning`, `onError`, `onStopped`, `onFileDone`.

**When callbacks run.** 4D dispatches `4D.SystemWorker` output only while the
creating process blocks inside `$worker.wait()`. The component therefore reads
the whole CLI conversation when a run ends, so events are delivered then:

| Kind | Delivered during |
| --- | --- |
| `onTranscript`, `onStats`, `onFileDone`, `onSpeechStart`, `onSpeechEnd` (file request) | `WaitForFile()` |
| `onReady`, `onStatusChange`, `onWarning`, `onError`, `onStopped` (microphone session) | `Stop()` |

This is a property of the 4D runtime, not a limitation of the CLI: a headless
`tool4d` process cannot interleave host code with a running child process. For
long audio, call `WaitForFile` with a generous timeout and read the collected
transcript, or transcribe in segments. Live partial results would require a
worker process that keeps calling into the CLI, which this component does not
pretend to offer.

## Lifecycle and shutdown

`Dispose()` releases this instance. The host should also stop orphaned workers
from its `On Exit` method:

```4d
cs.Moonshine.Transcriber.new().terminate()
```

`terminate()` is callable from a fresh instance: it finds every CLI process the
component started in this process, terminates it and waits a bounded time.
`compiled` in `GetState()` is the component's own `Is compiled mode`, so a host
can prove it loaded the packed package rather than interpreted sources.

## Errors

Errors are structured objects with a stable `code`:

| Code | Meaning |
| --- | --- |
| `invalid_arguments` | a required Text argument is missing or empty |
| `unsupported_architecture` | the requested `target` is unknown or unavailable |
| `missing_executable` | the bundled executable is not in `Resources/bin` |
| `unsupported_platform` | not macOS or Windows |
| `launch_failed` | 4D could not create the system worker |
| `process_error` / `process_terminated` | stderr or abnormal exit of a one-shot call |
| `cli_error` | the CLI exited non-zero and its `stderr` carried no recognisable envelope |
| `audio_decode_failed` | the audio file is not decodable (unsupported container) |
| `model_missing` | the CLI reports a missing model directory |
| `timeout` | the bounded wait for a one-shot call expired |
| `invalid_protocol` | a response was not the expected JSON object or protocol 1 |
| `file_missing` | the audio path does not exist |
| `not_running` | the method needs a running session |
| `busy` | a session or file request is already active |
| `start_timeout` / `stop_timeout` | bounded wait expired |

## Platform support

macOS 11 or later (universal, arm64 + x86_64) and Windows x64. Percent-encoded
paths, Unicode and spaces are supported; arguments are quoted by the process
adapter and never passed through a shell.
