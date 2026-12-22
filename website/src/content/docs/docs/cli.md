---
title: Command line
sidebar:
  order: 4
---

The executable also works on its own. Builds are published on the
[releases page](https://github.com/miyako/Moonshine/releases).

```sh
moonshine-cli --version
moonshine-cli models validate --model ./moonshine-v2-tiny-en
moonshine-cli transcribe --model ./moonshine-v2-tiny-en --input ./moonshine-v2-tiny-en/test-0.wav
```

Give the model folder without a trailing slash.

| Command | Purpose |
| --- | --- |
| `transcribe --model DIR --input FILE` | transcribe a file (`--format jsonl`, `json` or `text`) |
| `serve --model DIR` | capture session controlled on stdin |
| `check --model DIR` | check a model |
| `models list`, `info`, `validate` | inspect models |
| `devices`, `permission`, `backends`, `doctor` | report capabilities |

`serve` reads one JSON command per line: `pause`, `resume`, `flush`, `stop`, `get_stats`,
for example `{"type":"stop"}`.

Results go to stdout. A fatal error is written to stderr as one JSON document.
Run `moonshine-cli --help` for every option.
