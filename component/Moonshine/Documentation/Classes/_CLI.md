# cs._CLI

Internal helper. Resolves the component's bundled executable and runs one
one-shot command. Feature code must not use it directly.

## Constructor

`cs._CLI.new(executableName : Text; target : Text)`

`executableName` is a CLI basename (`^[a-z][a-z0-9-]{0,62}$`), never a path.
`target` is `"macOS-universal"` or `"Windows-x64"`; an empty target means the
platform default on macOS.

## Methods

| Method | Returns | Notes |
| --- | --- | --- |
| `resolve()` | Object | `{ok; file; platform}` or `{ok:False; error}`; the file is `Resources/bin/<platform>/<cli>` |
| `execute(arguments : Collection)` | Object | `{ok; stdout; stderr; exitCode; error}` from a one-shot run |
| `compiled` | Boolean | `Is compiled mode` of the host |

Resolution never consults `PATH` and never runs through a shell: each argument
is quoted by `cs._Process`.
