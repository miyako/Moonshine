// MS_Checked: validate first, allow long files, report every failure
var $resources; $model : 4D.Folder
var $audio : 4D.File
var $transcriber : cs.Moonshine.Transcriber
var $check; $error; $options; $segment : Object
var $report : Text

$resources:=Folder(Folder("/RESOURCES").platformPath; fk platform path)
$model:=$resources.folder("moonshine-v2-tiny-en")
$audio:=$model.file("test-0.wav")
$transcriber:=cs.Moonshine.Transcriber.new()

$check:=$transcriber.CheckModel(MS_Path($model))
If (Not($check.ok && $check.value.valid))
	ALERT("The model cannot be used: "+JSON Stringify($check.value.errors))
	return
End if

// The CLI process is stopped after 30 seconds unless you say otherwise
$options:=New object("model"; MS_Path($model); "timeoutSeconds"; 600)

If ($transcriber.TranscribeFile(MS_Path($audio); $options)="")
	$error:=$transcriber.GetLastError()  // refused: nothing was started
	ALERT($error.code+": "+$error.message)
	return
End if

If ($transcriber.WaitForFile(600000))
	For each ($segment; $transcriber.GetTranscript())
		$report:=$report+String($segment.start)+"s - "+String($segment.end)+"s  "+$segment.text+"\n"
	End for each
	ALERT($report)
Else
	$error:=$transcriber.GetLastError()  // started, then failed
	ALERT($error.code+": "+$error.message)
End if

$transcriber.Dispose()
