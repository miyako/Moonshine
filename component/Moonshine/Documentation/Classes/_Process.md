# cs._Process

Internal adapter over `4D.SystemWorker`. It owns argument quoting, launch and
bounded termination; it knows nothing about speech, models or the CLI protocol.

## Methods

| Method | Returns | Notes |
| --- | --- | --- |
| `quote(argument : Text)` | Text | platform-correct backslash/quote quoting |
| `command(file : 4D.File; arguments : Collection)` | Object | `{ok; command}` without launching |
| `execute(file; arguments)` | Object | one-shot: closes stdin, waits, returns `{ok; stdout; stderr; exitCode; error}` |
| `start(file; arguments; options)` | Object | long-running: `{ok; worker}`; `options` takes `timeoutSeconds` only, because 4D delivers output only to a caller blocked in `wait()` |
| `postMessage(worker; message : Text)` | Boolean | writes one line to stdin (LF appended when missing) |
| `terminate(worker; timeoutMS : Integer)` | Boolean | terminates and waits a bounded time |

Arguments must be Text, `4D.File` or `4D.Folder`; embedded NUL is rejected with
a strict byte-exact search. `execute` re-reads `exitCode` for up to two seconds
after `wait()` so a process that exits immediately after its last write is not
reported as `process_terminated`.
