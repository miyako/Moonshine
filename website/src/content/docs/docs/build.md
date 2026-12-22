---
title: Build from source
sidebar:
  order: 5
---

You need CMake 3.24+, a C++17 compiler (Apple clang or MSVC) and Python 3.9+.

```sh
python3 scripts/build_cli.py --root . --target macos-arm64
python3 -m unittest discover -s tests -v
```

Building the component needs all three targets (`macos-arm64`, `macos-x64`, `windows-x64`).
The full procedure is in the [README](https://github.com/miyako/Moonshine#build-from-source)
and [AGENTS.md](https://github.com/miyako/Moonshine/blob/main/AGENTS.md).

## This website

```sh
cd website
npm ci
npm run dev
```

Pushing changes under `website/` to `main` publishes the site.
