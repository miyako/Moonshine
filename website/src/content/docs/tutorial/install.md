---
title: 1. Install the component
sidebar:
  order: 1
---

Choose one of these.

**Dependency manager.** In `Project/Sources/dependencies.json`, or in the 4D *Dependencies* window:

```json
{
  "dependencies": {
    "Moonshine": { "github": "miyako/Moonshine", "tag": "1.0.1" }
  }
}
```

**Manual.** Download `Moonshine.zip` from the
[latest release](https://github.com/miyako/Moonshine/releases/latest), unzip it, and put
`Moonshine.4dbase` in your project's `Components/` folder.

Restart the project. The class is now available as `cs.Moonshine.Transcriber`.

Next: [get a model](../model/).
