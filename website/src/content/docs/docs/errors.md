---
title: Errors
sidebar:
  order: 2
---

`GetLastError()` and the `error` property of one-shot results have a `code` and a `message`.

## From the component

| Code | Meaning |
| --- | --- |
| `invalid_arguments`, `invalid_argument` | a required value is missing or has the wrong type |
| `file_missing` | the audio path does not exist |
| `busy` | a session or file request is already active |
| `not_running` | the method needs a running session |
| `unsupported_architecture`, `unsupported_platform` | no executable for this target |
| `missing_executable` | nothing found in `Resources/bin` |
| `launch_failed` | 4D could not start the process |
| `process_error`, `process_terminated` | a one-shot process failed or was stopped |
| `cli_error` | non-zero exit without a recognised error document |
| `invalid_protocol` | unexpected response |

## From the CLI

| Code | Exit status |
| --- | --- |
| `invalid_arguments`, `manifest_invalid`, `unsupported_language`, `unsupported_capability` | 2 |
| `model_missing`, `model_checksum_failed`, `model_incompatible`, `model_load_failed`, `unsupported_backend` | 3 |
| `audio_device_not_found`, `audio_permission_denied`, `audio_initialization_failed`, `audio_decode_failed`, `audio_overrun` | 4 |
| `inference_failed` | 5 |
| `protocol_invalid` | 6 |
| `output_failed` | 7 |
| `internal_error` | 1 |

## Common problems

**"model file path escapes the model directory"**: the model path ends with `/` or `\`. Remove the
trailing separator, as the tutorial's [`MS_Path`](../../tutorial/model/) method does.

**A long file stops after 30 seconds**: pass `timeoutSeconds` in the options.
