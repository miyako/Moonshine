---
title: Class reference
description: cs.Moonshine.Transcriber
sidebar:
  order: 1
---

## Constructor

`cs.Moonshine.Transcriber.new({options})`

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `target` | Text | platform | `"macOS-universal"` or `"Windows-x64"` |
| `model` | Text | none | default model folder for `TranscribeFile` |
| `backend` | Text | `"cpu"` | only `cpu` is available |

Creating an instance does not start a process or load a model.

## One-shot calls

Each returns `{ok; value}` or `{ok: False; error}`.

| Method | Result |
| --- | --- |
| `CheckModel(path)` | `value`: `valid`, `loadable`, `verified`, `model`, `architecture`, `engine`, `errors`, `warnings` |
| `GetModelInfo(path)` | the model manifest |
| `GetDevices()` | capture devices |
| `GetVersion()` | component, CLI and engine versions |

`CheckModel` returns `ok: True` for a rejected model: read `value.valid` and `value.errors`.

## File transcription

| Method | Result |
| --- | --- |
| `TranscribeFile(path; {options})` | request identifier, or `""` if refused |
| `WaitForFile(timeoutMS)` | `True` when the run finished cleanly. It blocks until the process ends; the process timeout bounds the wait |
| `GetTranscript()` | collection of segments |
| `GetStats()` | latest statistics |
| `GetState()` | `state`, `running`, `paused`, `session`, `model`, `backend`, `fileState`, `request`, `compiled` |
| `GetLastError()` | error of the latest job, or `{}` |

A segment looks like this. Times are in seconds.

```json
{"id":"utt-000001","text":"…","start":0,"end":3.845,"duration":3.845,"language":"en","isFinal":true}
```

One file request runs at a time on an instance.

## Microphone sessions

| Method | Meaning |
| --- | --- |
| `Start(options)` | starts capture; `model` is required |
| `Pause()` / `Resume()` | control capture |
| `Flush()` | finalizes the current utterance |
| `Stop()` | stops, collects the results |
| `IsRunning()` | whether a session is active |
| `Dispose()` | ends this instance's processes |
| `terminate()` | stops processes started by the component; call it in `On Exit` |

One session runs at a time on an instance.

## Options for `TranscribeFile` and `Start`

`model`, `language`, `backend`, `threads`, `device`, `vad` (`"energy"` or `"off"`),
`vadThresholdDB`, `vadHangoverMS`, `preRollMS`, `minUtteranceMS`, `maxUtteranceMS`,
`maxQueueMS`, `statsIntervalMS`, `timeoutSeconds` (default `30`).

Values are Text or numbers. A Boolean is ignored.

## Callbacks

Assign a `4D.Function` to `onReady`, `onTranscript`, `onSpeechStart`, `onSpeechEnd`,
`onStatusChange`, `onStats`, `onWarning`, `onError`, `onStopped` or `onFileDone`.

4D delivers process output only while your process waits for it, so callbacks run at the end:

| Callbacks | Run during |
| --- | --- |
| file request events | `WaitForFile` |
| microphone session events | `Stop` |
