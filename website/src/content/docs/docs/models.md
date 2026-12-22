---
title: Models
sidebar:
  order: 3
---

A model folder holds four files:

```text
moonshine-v2-tiny-en/
├── model.json                 manifest with architecture and file hashes
├── encoder_model.ort
├── decoder_model_merged.ort
└── tokens.txt
```

Two English models are pinned by SHA256 in `scripts/fetch_model.py`:

| Model | Encoder and decoder | Use |
| --- | --- | --- |
| `moonshine-v2-tiny-en` | about 44 MB | fastest; used by the tests |
| `moonshine-v2-base-en` | about 141 MB | larger and slower, more accurate |

```sh
python3 scripts/fetch_model.py --list
python3 scripts/fetch_model.py --model moonshine-v2-base-en --output /path/to/models
```

Models are MIT licensed by their [authors](https://github.com/usefulsensors/moonshine/blob/main/LICENSE).
The CLI never downloads them.
