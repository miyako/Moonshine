---
title: Overview
description: What the Moonshine component is and what it requires.
sidebar:
  order: 0
---

`Moonshine` is a 4D component that turns audio into text with the
[Moonshine](https://github.com/usefulsensors/moonshine) speech model, on the machine that runs 4D.

```text
4D process ── cs.Moonshine.Transcriber ── 4D.SystemWorker ── moonshine-cli
                                                             ├─ sherpa-onnx 2.0.4
                                                             └─ Moonshine v2 (ONNX)
```

No model is loaded and no audio is decoded inside 4D. The bundled executable does that work and
answers with one JSON object per line, which the component parses.

## Requirements

| Item | Requirement |
| --- | --- |
| 4D | 20.7 or later |
| Platform | macOS 11+ (arm64 and x86_64) or Windows x64 |
| Model | a Moonshine v2 model folder, downloaded separately |
| Audio | PCM WAV; other sample rates are resampled |

Windows on ARM is not supported by the component. A separate `windows-arm64` build of the CLI is
published for command-line use.

New here? Start with the [tutorial](../tutorial/).
