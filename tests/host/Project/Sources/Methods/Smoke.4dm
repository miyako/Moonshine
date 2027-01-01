//%attributes = {"invisible":true}
var $ignored : Integer
var $parameter; $name; $target; $audio; $model : Text
var $folderPath : Text
var $request; $result; $case; $report; $stats; $version : Object
var $requestID; $text; $language : Text
var $isFinal : Boolean
var $tool : cs.Moonshine.Transcriber
var $requestFile; $statusFile : 4D.File
var $renamedExecutable : 4D.File
var $invalid; $invalidAudio : Variant
var $transcripts : Collection
C_OBJECT(HOST_StatusFile)
C_TEXT(HOST_Phase; HOST_PreviousHandler)
$ignored:=Get database parameter(User param value; $parameter)
If (Is Windows)
	$requestFile:=File($parameter; fk platform path)
Else
	$requestFile:=File($parameter; fk posix path)
End if
$request:=JSON Parse($requestFile.getText())
If (Is Windows)
	$statusFile:=File($request.status; fk platform path)
Else
	$statusFile:=File($request.status; fk posix path)
End if
$statusFile.setText("{\"success\":false,\"phase\":\"starting\"}")
HOST_StatusFile:=$statusFile
HOST_Phase:="constructor"
// No handler is installed in a fresh headless run, and copying that Null into a
// Text process variable raises -10718 before the real failure is recorded.
HOST_PreviousHandler:=""
If (Value type(Method called on error(ek local))=Is text)
	HOST_PreviousHandler:=Method called on error(ek local)
End if
ON ERR CALL("Host_error"; ek local)
$target:="macOS-universal"
If (Is Windows)
	$target:="Windows-x64"
End if
$model:=String($request.model)
$audio:=String($request.audio)
$tool:=cs.Moonshine.Transcriber.new(New object("target"; $target))
$report:=New object("success"; True; "finished"; False; "cases"; New collection)
$report.compiled:=(Bool($tool.GetState().compiled))
HOST_Phase:="renamed executable"
If (Is Windows)
	$renamedExecutable:=File($request.executable; fk platform path)
Else
	$renamedExecutable:=File($request.executable; fk posix path)
End if
$report.renamedExecutable:=cs.Moonshine._Process.new().execute($renamedExecutable; New collection("backends"))
If (Not($report.renamedExecutable.ok))
	$report.success:=False
End if
HOST_Phase:="feature cases"
If ($request.expectCompiled#$report.compiled)
	$report.success:=False
End if
// Case 1: model validation is a real component call: it resolves the bundled
// executable, launches it, and reports the model the host intends to use.
$case:=$tool.CheckModel($model)
$case.stdout:=$case.value.model
$case.stderr:=""
$case.exitCode:=0
$report.cases.push($case)
If (Not($case.ok))
	$report.success:=False
Else
	If (($case.value.valid#True) | ($case.value.loadable#True))
		$report.success:=False
	End if
End if
// Case 2: real speech in, real text out, through the bundled CLI process.
HOST_Phase:="transcription"
$requestID:=$tool.TranscribeFile($audio; New object("model"; $model))
HOST_Phase:="transcription:request"
If (Not($tool.WaitForFile(180000)))
	$report.success:=False
End if
HOST_Phase:="transcription:wait"
$transcripts:=$tool.GetTranscript()
HOST_Phase:="transcription:transcripts"
$stats:=$tool.GetStats()
HOST_Phase:="transcription:stats"
// Choose evaluates every argument, so read the first transcript only when it
// exists: a failed transcription must report an empty case, not an index error.
$text:=""
$language:=""
$isFinal:=False
If ($transcripts.length>0)
	$text:=$transcripts[0].text
	$language:=$transcripts[0].language
	$isFinal:=$transcripts[0].isFinal
End if
$case:=New object("ok"; ($transcripts.length=1); "stdout"; $text; "stderr"; ""; "exitCode"; 0; "value"; New object("count"; $transcripts.length; "text"; $text; "language"; $language; "isFinal"; $isFinal))
$report.transcription:=New object("request"; $requestID; "realTimeFactor"; Choose(Value type($stats.realTimeFactor)=Is real; $stats.realTimeFactor; -1); "segmentCount"; $transcripts.length)
If ($transcripts.length#1)
	$report.success:=False
End if
$report.cases.push($case)
HOST_Phase:="missing model"
$case:=$tool.CheckModel("definitely-missing-model")
$report.missingModel:=$case
If (($case.ok#True) | ($case.value.valid#False) | ($case.value.errors.length#1))
	$report.success:=False
End if
HOST_Phase:="missing audio"
$report.missingAudio:=$tool.TranscribeFile("definitely-missing.wav"; New object("model"; $model))
If (($report.missingAudio#"") | ($tool.GetLastError().code#"file_missing"))
	$report.success:=False
End if
// The component and the bundled CLI must report the same version; keep the
// literal here so a version bump cannot leave the fixture stale.
$version:=$tool.GetVersion()
$report.version:=New object("request"; $version; "value"; $version.value)
If (Not($version.value.version="21.0.1"))
	$report.success:=False
End if
HOST_Phase:="unsupported target"
$result:=cs.Moonshine.Transcriber.new(New object("target"; "unsupported-arm-target")).GetVersion()
$report.unsupported:=$result
If ($result.error.code#"unsupported_architecture")
	$report.success:=False
End if
HOST_Phase:="missing executable"
$result:=cs.Moonshine._CLI.new("missing-cli"; $target).execute(New collection("--version"))
$report.missing:=$result
If ($result.error.code#"missing_executable")
	$report.success:=False
End if
HOST_Phase:="launch failure"
$result:=cs.Moonshine._Process.new().execute($requestFile; New collection)
$report.launch:=$result
If ($result.error.code#"launch_failed")
	$report.success:=False
End if
// Undecodable audio exercises the CLI error envelope through the public API.
HOST_Phase:="invalid audio"
$invalidAudio:=$statusFile.parent.file("invalid-audio.wav")
$invalidAudio.setText("this is not a RIFF/WAVE payload")
$requestID:=$tool.TranscribeFile($invalidAudio.path; New object("model"; $model))
$report.invalidAudio:=New object("request"; $requestID; "done"; $tool.WaitForFile(60000); "code"; $tool.GetLastError().code; "state"; $tool.GetState().fileState)
If (($report.invalidAudio.code#"audio_decode_failed") | ($report.invalidAudio.state#"failed"))
	$report.success:=False
End if
HOST_Phase:="Folder argument"
$result:=cs.Moonshine._CLI.new("moonshine-cli"; $target).execute(New collection("models"; "info"; "--model"; $model))
$report.folderArgument:=$result
If (Not($result.ok))
	$report.success:=False
End if
HOST_Phase:="File argument"
$result:=cs.Moonshine._CLI.new("moonshine-cli"; $target).execute(New collection("models"; "info"; "--model"; $audio))
$report.fileArgument:=$result
If ($result.ok | ($result.error.code#"cli_error"))
	$report.success:=False
End if
$report.rejectedArguments:=New collection
HOST_Phase:="scalar arguments"
For each ($invalid; New collection(123; 1.25; True; False; Null; Current date; Current time; New collection; New object))
	$result:=cs.Moonshine._Process.new().execute($requestFile; New collection($invalid))
	$report.rejectedArguments.push(New object("type"; Value type($invalid); "result"; $result))
	If ($result.ok | ($result.error.code#"invalid_argument"))
		$report.success:=False
	End if
End for each
$report.rejectedNul:=New collection
HOST_Phase:="NUL arguments"
For each ($name; New collection(Char(0)+"prefix"; "middle"+Char(0)+"suffix"; "trailing"+Char(0)))
	$result:=cs.Moonshine._Process.new().execute($requestFile; New collection($name))
	$report.rejectedNul.push($result)
	If ($result.ok | ($result.error.code#"invalid_argument"))
		$report.success:=False
	End if
End for each
$report.missingFile:=cs.Moonshine._Process.new().execute(Null; New collection)
$report.missingArguments:=cs.Moonshine._Process.new().execute($requestFile; Null)
If ($report.missingFile.ok | ($report.missingFile.error.code#"invalid_argument"))
	$report.success:=False
End if
If ($report.missingArguments.ok | ($report.missingArguments.error.code#"invalid_argument"))
	$report.success:=False
End if
HOST_Phase:="shutdown"
$report.disposed:=$tool.Dispose()
$report.finished:=True
ON ERR CALL(HOST_PreviousHandler; ek local)
$statusFile.setText(JSON Stringify($report))
HOST_StatusFile:=Null
HOST_Phase:=""
HOST_PreviousHandler:=""
QUIT 4D
