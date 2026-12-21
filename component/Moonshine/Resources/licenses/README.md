# Bundled dependency notices

The component ships a statically linked `moonshine-cli` executable. No dynamic
library is redistributed, so the notices below cover statically linked code.

| Component | License | Notice |
| --- | --- | --- |
| Moonshine CLI (this repository) | MIT | `Moonshine-MIT.txt` |
| sherpa-onnx | Apache-2.0 | `sherpa-onnx-Apache-2.0.txt` |
| ONNX Runtime (statically linked by sherpa-onnx) | MIT | `onnxruntime-MIT.txt` |
| kaldi-native-fbank (statically linked by sherpa-onnx) | Apache-2.0 | `sherpa-onnx-Apache-2.0.txt` |
| nlohmann/json (header only) | MIT | `nlohmann-json-MIT.txt` |
| miniaudio (header only) | MIT-0 / public domain | `miniaudio-MIT-0.txt` |

Speech models are **not** bundled. The host supplies a model directory; the
Moonshine model files are distributed by their own upstream project under the
MIT license. See `models/registry.json` in this repository for the exact
upstream repositories, revisions and file digests used by the test suite.

This file records the licenses of redistributed code. It is not a legal audit.
