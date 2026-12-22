// MS_First: transcribe one WAV file
var $resources; $model : 4D.Folder
var $audio : 4D.File
var $transcriber : cs.Moonshine.Transcriber
var $segments : Collection

$resources:=Folder(Folder("/RESOURCES").platformPath; fk platform path)
$model:=$resources.folder("moonshine-v2-tiny-en")
$audio:=$model.file("test-0.wav")

$transcriber:=cs.Moonshine.Transcriber.new()
$transcriber.TranscribeFile(MS_Path($audio); New object("model"; MS_Path($model)))

If ($transcriber.WaitForFile(60000))
	$segments:=$transcriber.GetTranscript()
	ALERT($segments[0].text)
Else
	ALERT($transcriber.GetLastError().message)
End if

$transcriber.Dispose()
