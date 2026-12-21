// Moonshine speech-to-text facade. Every model load, audio decode, voice
// activity decision and inference call happens in the bundled moonshine-cli
// process; this class only launches it, speaks the line-delimited JSON protocol
// and keeps the latest state. It parses no audio and runs no inference in 4D.
property _cli : cs._CLI
property _options : Object
property _worker : 4D.SystemWorker
property _fileWorker : 4D.SystemWorker
property _state : Text
property _fileState : Text
property _residual : Text
property _fileResidual : Text
property _session : Text
property _request : Text
property _transcripts : Collection
property _stats : Object
property _lastError : Object
property _modelInfo : Object
property _pausedInput : Boolean
property onReady : Variant
property onTranscript : Variant
property onSpeechStart : Variant
property onSpeechEnd : Variant
property onStatusChange : Variant
property onStats : Variant
property onWarning : Variant
property onError : Variant
property onStopped : Variant
property onFileDone : Variant

Class constructor($options : Object)
	var $target : Text
	This._options:=New object("backend"; "cpu"; "timeoutSeconds"; 30)
	If ($options#Null)
		This._options:=This._merge(This._options; $options)
	End if
	$target:="macOS-universal"
	If (Is Windows)
		$target:="Windows-x64"
	End if
	If (Value type(This._options.target)=Is text)
		$target:=This._options.target
	End if
	This._cli:=cs._CLI.new("moonshine-cli"; $target)
	This._state:="created"
	This._fileState:="idle"
	This._residual:=""
	This._fileResidual:=""
	This._session:=""
	This._request:=""
	This._modelInfo:=Null
	This._stats:=Null
	This._lastError:=Null
	This._pausedInput:=False
	This._transcripts:=New collection

// ---------------------------------------------------------------- one-shot API

Function GetVersion()->$result : Object
	$result:=This._decode(This._cli.execute(New collection("--version"; "--json")))
	If ($result.ok)
		$result.value.component:="Moonshine"
		$result.value.class:="Transcriber"
	End if

Function GetDevices()->$result : Object
	$result:=This._decode(This._cli.execute(New collection("devices"; "--json")))

Function GetModelInfo($path : Text)->$result : Object
	$result:=This._decode(This._cli.execute(New collection("models"; "info"; "--model"; $path; "--json")))

Function CheckModel($path : Text)->$result : Object
	var $raw; $payload : Object
	var $errors : Collection
	var $message : Variant
	$errors:=New collection
	$result:=New object("ok"; True; "value"; New object("valid"; False; "loadable"; False; "verified"; False; "model"; ""; "architecture"; "moonshine-v2"; "engine"; "sherpa-onnx"; "errors"; $errors; "warnings"; New collection))
	$raw:=This._cli.execute(New collection("models"; "validate"; "--model"; $path; "--json"))
	If (Not($raw.ok))
		// A rejected model is a successful check that reports why: the caller
		// asks whether the model can be used, not whether the CLI exited zero.
		$payload:=This._errorDocument($raw.stderr)
		If ($payload=Null)
			$errors.push("model validation failed")
		Else
			$errors.push(This._text($payload; "message"; "model validation failed"))
		End if
		return $result
	End if
	$payload:=This._parsePayload($raw.stdout)
	If ($payload=Null)
		$result.ok:=False
		$result.error:=New object("code"; "invalid_protocol"; "message"; "CLI response must be a JSON object")
		return $result
	End if
	$result.value.valid:=(Value type($payload.valid)=Is Boolean) & $payload.valid
	$result.value.loadable:=(Value type($payload.loadable)=Is Boolean) & $payload.loadable
	$result.value.verified:=(Value type($payload.verified)=Is Boolean) & $payload.verified
	$result.value.model:=This._text($payload; "model"; "")
	$result.value.architecture:=This._text($payload; "architecture"; "")
	$result.value.engine:=This._text($payload; "engine"; "sherpa-onnx")
	If ((Value type($payload.errors)=Is collection) & ($payload.errors.length>0))
		For each ($message; $payload.errors)
			$result.value.errors.push(This._stream($message))
		End for each
	End if
	return $result

// ------------------------------------------------------------------- session

Function Start($options : Object)->$ok : Boolean
	var $arguments; $extra : Collection
	var $resolved; $raw : Object
	var $model : Text
	If (This.IsRunning())
		This._fail("busy"; "a microphone session is already running")
		return False
	End if
	If ($options=Null)
		$options:=New object
	End if
	$model:=This._text($options; "model"; "")
	If ($model="")
		This._fail("invalid_arguments"; "model is required")
		return False
	End if
	$resolved:=This._cli.resolve()
	If (Not($resolved.ok))
		This._lastError:=$resolved.error
		This._state:="failed"
		return False
	End if
	This._reset()
	This._state:="starting"
	$arguments:=New collection("serve"; "--model"; $model; "--format"; "jsonl")
	This._append($arguments; $options)
	$raw:=This._launch($resolved.file; $arguments; "session"; This._timeout($options))
	If (Not($raw.ok))
		This._state:="failed"
		This._lastError:=$raw.error
		return False
	End if
	This._worker:=$raw.worker
	This._remember("session"; This._worker)
	// The launch succeeded; the CLI's own ready/final events are drained by Stop().
	This._state:="listening"
	$ok:=True
	return True

Function Stop()->$ok : Boolean
	If (This._worker=Null)
		This._fail("not_running"; "no session is running")
		return False
	End if
	$ok:=This._send(New object("type"; "stop"))
	If (Not($ok))
		return False
	End if
	This._state:="stopping"
	This._finish("session")
	This._terminateWorker("session")
	This._state:=Choose((This._lastError=Null); "stopped"; "failed")
	$ok:=(This._state="stopped")
	return $ok

Function Pause()->$ok : Boolean
	If (Not(This.IsRunning()))
		This._fail("not_running"; "Pause requires a running session")
		return False
	End if
	If (This._pausedInput)
		return True
	End if
	$ok:=This._send(New object("type"; "pause"))
	If ($ok)
		This._pausedInput:=True
	End if

Function Resume()->$ok : Boolean
	If (Not(This.IsRunning()))
		This._fail("not_running"; "Resume requires a running session")
		return False
	End if
	If (Not(This._pausedInput))
		return True
	End if
	$ok:=This._send(New object("type"; "resume"))
	If ($ok)
		This._pausedInput:=False
	End if

Function Flush()->$ok : Boolean
	If (Not(This.IsRunning()))
		This._fail("not_running"; "Flush requires a running session")
		return False
	End if
	$ok:=This._send(New object("type"; "flush"))

Function IsRunning()->$running : Boolean
	$running:=((This._state="starting") | (This._state="listening") | (This._state="paused") | (This._state="processing") | (This._state="stopping"))

Function GetState()->$state : Object
	var $model : Text
	$model:=This._text(This._options; "model"; "")
	// "compiled" is evaluated inside the component: a host that loads the packed
	// package is itself interpreted, so it cannot report this on its own.
	$state:=New object("state"; This._state; "running"; This.IsRunning(); "paused"; This._pausedInput; "session"; This._session; "model"; $model; "backend"; This._text(This._options; "backend"; "cpu"); "fileState"; This._fileState; "request"; This._request; "compiled"; Is compiled mode)

Function GetStats()->$stats : Object
	If (This._stats=Null)
		return New object
	End if
	return This._stats

Function GetLastError()->$error : Object
	If (This._lastError=Null)
		return New object
	End if
	return This._lastError

Function GetTranscript()->$transcripts : Collection
	return This._transcripts.copy()

// --------------------------------------------------------------- file input

// Starts an independent one-shot worker so file transcription never disturbs a
// microphone session. Events are delivered through the callbacks; the returned
// request identifier identifies this run.
Function TranscribeFile($path : Text; $options : Object)->$requestID : Text
	var $arguments : Collection
	var $resolved; $raw : Object
	var $model : Text
	// The error accessor always describes the most recent job.
	This._lastError:=Null
	If (Not(Value type($path)=Is text) | ($path=""))
		This._fail("invalid_arguments"; "path is required")
		return ""
	End if
	If (Not(This._exists($path)))
		This._fail("file_missing"; "audio file does not exist: "+$path)
		return ""
	End if
	If (This._fileState="running")
		This._fail("busy"; "a file transcription is already running")
		return ""
	End if
	If ($options=Null)
		$options:=New object
	End if
	$model:=This._text($options; "model"; This._text(This._options; "model"; ""))
	If ($model="")
		This._fail("invalid_arguments"; "model is required")
		return ""
	End if
	$resolved:=This._cli.resolve()
	If (Not($resolved.ok))
		This._lastError:=$resolved.error
		return ""
	End if
	$arguments:=New collection("transcribe"; "--input"; $path; "--model"; $model; "--format"; "jsonl")
	This._append($arguments; $options)
	This._fileResidual:=""
	This._fileState:="running"
	This._request:=Generate UUID
	$raw:=This._launch($resolved.file; $arguments; "file"; This._timeout($options))
	If (Not($raw.ok))
		This._fileState:="failed"
		This._lastError:=$raw.error
		return ""
	End if
	This._fileWorker:=$raw.worker
	This._remember("file"; This._fileWorker)
	return This._request

// Wait for the current file transcription to finish. A bounded wait keeps the
// host in control; an unfinished run stays observable through GetState().
Function WaitForFile($timeoutMS : Integer)->$ok : Boolean
	If (This._fileWorker=Null)
		$ok:=(This._fileState="stopped")
		return $ok
	End if
	// The CLI transcribes the whole file and exits, so this blocks for the run;
	// the system worker timeout bounds it.
	This._finish("file")
	If (This._fileState="stopped")
		This._terminateWorker("file")
	End if
	$ok:=(This._fileState="stopped")

// --------------------------------------------------------------- lifecycle

Function Dispose()->$ok : Boolean
	This._terminateWorker("session")
	This._terminateWorker("file")
	This._forget()
	This._state:="disposed"
	This._fileState:="idle"
	$ok:=True

// Callable from a fresh instance, e.g. the host's On Exit method: it stops the
// workers this component started in this process and succeeds when none run.
Function terminate()->$ok : Boolean
	var $session; $file : 4D.SystemWorker
	var $raw : Variant
	$ok:=True
	// An unset interprocess slot holds no object, and assigning that (or Null,
	// which raises -10718) straight to a 4D.SystemWorker variable fails, so the
	// handle is inspected through a Variant first.
	$raw:=<>moonshineSessionWorker
	<>moonshineSessionWorker:=New object
	If (Value type($raw)=Is object)
		If (OB Instance of($raw; 4D.SystemWorker))
			$session:=$raw
			If (Not(cs._Process.new().terminate($session; 5000)))
				$ok:=False
			End if
		End if
	End if
	$raw:=<>moonshineFileWorker
	<>moonshineFileWorker:=New object
	If (Value type($raw)=Is object)
		If (OB Instance of($raw; 4D.SystemWorker))
			$file:=$raw
			If (Not(cs._Process.new().terminate($file; 5000)))
				$ok:=False
			End if
		End if
	End if
	This._worker:=Null
	This._fileWorker:=Null
	This._state:="stopped"
	This._fileState:="idle"
	return $ok

// ------------------------------------------------------------ event handling

Function _launch($file : 4D.File; $arguments : Collection; $channel : Text; $timeoutSeconds : Real)->$result : Object
	var $settings : Object
	$settings:=New object
	$settings.timeoutSeconds:=$timeoutSeconds
	// 4D dispatches system worker callbacks only while the creating process
	// blocks in wait(), so the component reads the conversation after exit.
	$result:=cs._Process.new().start($file; $arguments; $settings)

Function _finish($channel : Text)
	var $worker : 4D.SystemWorker
	var $code : Integer
	If ($channel="file")
		$worker:=This._fileWorker
	Else
		$worker:=This._worker
	End if
	If ($worker=Null)
		return
	End if
	$worker.wait()
	$code:=$worker.exitCode
	This._ingest($worker.response; $channel)
	If (Not(This._blank($worker.responseError)))
		This._inform(This.onWarning; New object("code"; "stderr"; "message"; $worker.responseError))
	End if
	// A final event may lack its terminating LF; close the residual line.
	This._ingest(Char(10); $channel)
	If (($code#Null) & ($code#0))
		If (This._lastError=Null)
			// Fatal CLI errors are written to stderr as a protocol envelope while
			// stdout stays data-only, so recover the structured cause here.
			var $envelope : Object
			$envelope:=This._lastEnvelope($worker.responseError)
			If ($envelope#Null)
				This._lastError:=$envelope.error
			Else
				This._lastError:=New object("code"; "cli_error"; "message"; "the CLI exited with status "+String($code); "details"; $worker.responseError)
			End if
		End if
		If ($channel="file")
			This._fileState:="failed"
		Else
			This._state:="failed"
		End if
	End if
	If ($channel="file")
		If (This._fileState="running")
			This._fileState:=Choose((This._lastError=Null); "stopped"; "failed")
		End if
	Else
		If ((This._state#"stopped") & (This._state#"failed"))
			This._state:=Choose((This._lastError=Null); "stopped"; "failed")
		End if
	End if

Function _ingest($text : Variant; $channel : Text)
	If (Value type($text)#Is text)
		return
	End if
	If ($channel="file")
		This._fileResidual+=Replace string($text; Char(13); "")
	Else
		This._residual+=Replace string($text; Char(13); "")
	End if
	This._drain($channel)

// The CLI reports fatal startup/argument failures on stderr as one encoded
// envelope; return the last well-formed error object, or Null.
Function _lastEnvelope($text : Variant)->$envelope : Object
	var $lines : Collection
	var $line : Text
	var $payload : Variant
	var $previous : Text
	var $parseErrors : Collection
	var CLI_LastErrors : Collection
	$envelope:=Null
	If (Value type($text)#Is text)
		return $envelope
	End if
	If (This._blank($text))
		return $envelope
	End if
	$lines:=Split string(Replace string($text; Char(13); ""); Char(10))
	For each ($line; $lines)
		If (This._blank($line))
			Continue
		End if
		$previous:=Method called on error(ek local)
		CLI_LastErrors:=Null
		ON ERR CALL("_CaptureError"; ek local)
		$payload:=JSON Parse($line)
		ON ERR CALL($previous; ek local)
		$parseErrors:=CLI_LastErrors
		CLI_LastErrors:=Null
		If (($parseErrors=Null) & (Value type($payload)=Is object))
			If ((Value type($payload.error)=Is object) & (Value type($payload.error.code)=Is text))
				$envelope:=$payload
			End if
		End if
	End for each
	return $envelope

// The CLI may deliver arbitrary fragments, so keep the residual text and parse
// only complete lines.
Function _drain($channel : Text)
	var $newline; $line : Integer
	var $text : Text
	var $payload : Variant
	If ($channel="file")
		$text:=This._fileResidual
	Else
		$text:=This._residual
	End if
	$newline:=Position(Char(10); $text; *)
	While ($newline>0)
		$line:=Position(Char(10); $text; *)
		$payload:=Substring($text; 1; $line-1)
		$text:=Substring($text; $line+1)
		If (Not(This._blank($payload)))
			This._event($payload; $channel)
		End if
		$newline:=Position(Char(10); $text; *)
	End while
	If ($channel="file")
		This._fileResidual:=$text
	Else
		This._residual:=$text
	End if

Function _event($line : Text; $channel : Text)->$ok : Boolean
	var $payload : Variant
	var $type : Integer
	var $previous : Text
	var $parseErrors : Collection
	var CLI_LastErrors : Collection
	$previous:=Method called on error(ek local)
	CLI_LastErrors:=Null
	ON ERR CALL("_CaptureError"; ek local)
	$payload:=JSON Parse($line)
	ON ERR CALL($previous; ek local)
	$parseErrors:=CLI_LastErrors
	CLI_LastErrors:=Null
	If (($parseErrors#Null) | (Value type($payload)#Is object))
		return False
	End if
	$type:=Value type($payload.protocol)
	If (($type#Is real) & ($type#Is longint))
		return False
	End if
	If (Num($payload.protocol)#1)
		return False
	End if
	$ok:=True
	Case of
		: ($payload.kind="ready")
			If ($channel="file")
				This._modelInfo:=$payload.model
			Else
				This._session:=$payload.session
				This._modelInfo:=$payload.model
				This._state:="listening"
				This._inform(This.onReady; $payload)
			End if
		: ($payload.kind="status")
			If ($channel#"file")
				This._state:=This._text($payload; "state"; This._state)
				This._inform(This.onStatusChange; $payload)
			End if
		: ($payload.kind="speech")
			Case of
				: ($payload.state="start")
					This._inform(This.onSpeechStart; $payload)
				Else
					This._inform(This.onSpeechEnd; $payload)
			End case
		: ($payload.kind="final")
			This._transcripts.push(New object("id"; "utt-"+String($payload.segmentId; "000000"); "text"; $payload.text; "start"; Num($payload.start)/1000; "end"; Num($payload.end)/1000; "duration"; (Num($payload.end)-Num($payload.start))/1000; "language"; String($payload.language); "isFinal"; True))
			This._inform(This.onTranscript; $payload)
		: ($payload.kind="stats")
			This._stats:=$payload
			This._inform(This.onStats; $payload)
		: ($payload.kind="warning")
			This._inform(This.onWarning; $payload)
		: ($payload.kind="error")
			This._lastError:=$payload.error
			If ($channel="file")
				This._fileState:="failed"
			Else
				This._state:="failed"
			End if
			This._inform(This.onError; $payload)
		: ($payload.kind="stopped")
			If ($channel="file")
				This._fileState:="stopped"
				This._inform(This.onFileDone; $payload)
			Else
				This._state:="stopped"
				This._inform(This.onStopped; $payload)
			End if
	End case

// ---------------------------------------------------------------- utilities

Function _decode($raw : Object)->$decoded : Object
	var $payload : Variant
	var $previous : Text
	var $parseErrors : Collection
	var CLI_LastErrors : Collection
	var $result : Object
	var $type : Integer
	If ($raw=Null)
		return New object("ok"; False; "error"; New object("code"; "invalid_argument"; "message"; "CLI result is required"))
	End if
	If (Not($raw.ok))
		return $raw
	End if
	$previous:=Method called on error(ek local)
	CLI_LastErrors:=Null
	ON ERR CALL("_CaptureError"; ek local)
	$payload:=JSON Parse($raw.stdout)
	ON ERR CALL($previous; ek local)
	$parseErrors:=CLI_LastErrors
	CLI_LastErrors:=Null
	$result:=$raw
	$result.ok:=False
	If (($parseErrors#Null) | (Value type($payload)#Is object))
		$result.error:=New object("code"; "invalid_protocol"; "message"; "CLI response must be a JSON object"; "details"; $parseErrors)
		return $result
	End if
	// Single-document results (models info/validate, --version --json) need not
	// announce a protocol; a payload that announces one must announce version 1.
	If (Position("\"protocol\""; $raw.stdout; *)>0)
		$type:=Value type($payload.protocol)
		If (($type#Is real) & ($type#Is longint))
			$result.error:=New object("code"; "invalid_protocol"; "message"; "Unsupported CLI protocol version")
			return $result
		End if
		If (Num($payload.protocol)#1)
			$result.error:=New object("code"; "invalid_protocol"; "message"; "Unsupported CLI protocol version")
			return $result
		End if
	End if
	$result.ok:=True
	$result.value:=$payload
	return $result

Function _parsePayload($text : Text)->$value : Object
	var $previous : Text
	var $parseErrors : Collection
	var CLI_LastErrors : Collection
	If (Not(Value type($text)=Is text))
		return Null
	End if
	If (This._blank($text))
		return Null
	End if
	$previous:=Method called on error(ek local)
	CLI_LastErrors:=Null
	ON ERR CALL("_CaptureError"; ek local)
	$value:=JSON Parse($text)
	ON ERR CALL($previous; ek local)
	$parseErrors:=CLI_LastErrors
	CLI_LastErrors:=Null
	If (($parseErrors#Null) | (Value type($value)#Is object))
		return Null
	End if
	return $value

Function _errorDocument($stream : Text)->$error : Object
	var $payload : Variant
	var $previous : Text
	var $parseErrors : Collection
	var CLI_LastErrors : Collection
	If (Not(Value type($stream)=Is text))
		return Null
	End if
	If (This._blank($stream))
		return Null
	End if
	$previous:=Method called on error(ek local)
	CLI_LastErrors:=Null
	ON ERR CALL("_CaptureError"; ek local)
	$payload:=JSON Parse($stream)
	ON ERR CALL($previous; ek local)
	$parseErrors:=CLI_LastErrors
	CLI_LastErrors:=Null
	If ($parseErrors#Null)
		return Null
	End if
	If (Value type($payload)#Is object)
		return Null
	End if
	If (Value type($payload.error)=Is object)
		return $payload.error
	End if
	return Null

Function _send($command : Object)->$ok : Boolean
	If (This._worker=Null)
		return False
	End if
	$ok:=cs._Process.new().postMessage(This._worker; JSON Stringify($command))

Function _append($arguments : Collection; $options : Object)
	var $pairs : Collection
	var $pair : Object
	var $value : Variant
	$pairs:=New collection(New object("key"; "threads"; "flag"; "--threads"); New object("key"; "backend"; "flag"; "--backend"); New object("key"; "language"; "flag"; "--language"); New object("key"; "device"; "flag"; "--device"); New object("key"; "vad"; "flag"; "--vad"); New object("key"; "vadThresholdDB"; "flag"; "--vad-threshold-db"); New object("key"; "vadHangoverMS"; "flag"; "--vad-hangover-ms"); New object("key"; "preRollMS"; "flag"; "--pre-roll-ms"); New object("key"; "minUtteranceMS"; "flag"; "--min-utterance-ms"); New object("key"; "maxUtteranceMS"; "flag"; "--max-utterance-ms"); New object("key"; "maxQueueMS"; "flag"; "--max-queue-ms"); New object("key"; "statsIntervalMS"; "flag"; "--stats-interval-ms"); New object("key"; "source"; "flag"; "--source"); New object("key"; "input"; "flag"; "--input"))
	For each ($pair; $pairs)
		$value:=$options[$pair.key]
		If ((Value type($value)=Is text) | (Value type($value)=Is real) | (Value type($value)=Is longint))
			$arguments.push($pair.flag)
			$arguments.push(String($value))
		End if
	End for each

Function _reset()
	This._transcripts:=New collection
	This._residual:=""
	This._session:=""
	This._stats:=Null
	This._lastError:=Null
	This._pausedInput:=False
	This._modelInfo:=Null

// A fresh instance must be able to stop a session started by another one, so the
// live handles live in interprocess variables. They are deliberately two typed
// slots, not a Collection: compiled component code cannot store a live
// 4D.SystemWorker in a Collection (push() raises -10716 Object or Collection
// Expected and leaves the collection empty), while a plain assignment works.
Function _remember($channel : Text; $worker : 4D.SystemWorker)
	If ($channel="file")
		<>moonshineFileWorker:=$worker
	Else
		<>moonshineSessionWorker:=$worker
	End if

Function _forget()
	<>moonshineSessionWorker:=New object
	<>moonshineFileWorker:=New object

Function _terminateWorker($channel : Text)
	If ($channel="file")
		If (This._fileWorker#Null)
			cs._Process.new().terminate(This._fileWorker; 5000)
		End if
		This._fileWorker:=Null
		If (This._fileState="running")
			This._fileState:="stopped"
		End if
	Else
		If (This._worker#Null)
			cs._Process.new().terminate(This._worker; 5000)
		End if
		This._worker:=Null
	End if
	This._forget()

Function _fail($code : Text; $message : Text)
	This._lastError:=New object("code"; $code; "message"; $message)

Function _inform($callback : Variant; $event : Object)
	var $previous : Text
	var $handlerErrors : Collection
	var CLI_LastErrors : Collection
	If (Not(OB Instance of($callback; 4D.Function)))
		return
	End if
	// A host callback must never bring the CLI session down.
	$previous:=Method called on error(ek local)
	CLI_LastErrors:=Null
	ON ERR CALL("_CaptureError"; ek local)
	$callback.call($event)
	ON ERR CALL($previous; ek local)
	$handlerErrors:=CLI_LastErrors
	CLI_LastErrors:=Null

Function _merge($base : Object; $overrides : Object)->$merged : Object
	var $names : Collection
	var $name : Text
	$merged:=New object
	$names:=OB Keys($base)
	$names:=$names.concat(OB Keys($overrides))
	For each ($name; $names)
		If ($overrides[$name]#Null)
			$merged[$name]:=$overrides[$name]
		Else
			$merged[$name]:=$base[$name]
		End if
	End for each

Function _exists($path : Text)->$exists : Boolean
	var $file : 4D.File
	If (Is Windows)
		$file:=File($path; fk platform path)
	Else
		$file:=File($path; fk posix path)
	End if
	$exists:=($file.exists & (Not($file.isFolder)))
	return $exists

Function _blank($text : Text)->$blank : Boolean
	var $i; $code : Integer
	$blank:=True
	For ($i; 1; Length($text))
		$code:=Character code($text[[$i]])
		If (($code#32) & ($code#9) & ($code#10) & ($code#13))
			$blank:=False
			return False
		End if
	End for
	return $blank

Function _text($object : Object; $key : Text; $default : Text)->$value : Text
	If ($object=Null)
		return $default
	End if
	If (Value type($object[$key])=Is text)
		return $object[$key]
	End if
	return $default

Function _stream($data : Variant)->$text : Text
	If (Value type($data)=Is text)
		return $data
	End if
	If (Value type($data)=Is BLOB)
		return BLOB to text($data; UTF8 text format)
	End if
	return ""

Function _timeout($options : Object)->$seconds : Real
	$seconds:=30
	If (($options#Null) & (Value type($options.timeoutSeconds)=Is real))
		$seconds:=$options.timeoutSeconds
	End if

Function _timeoutMS($options : Object)->$milliseconds : Integer
	$milliseconds:=Round(This._timeout($options)*1000; 0)
