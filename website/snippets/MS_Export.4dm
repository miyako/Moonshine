// MS_Export: transcribe, then write subtitles next to the database
var $resources; $model : 4D.Folder
var $transcriber : cs.Moonshine.Transcriber
var $target : 4D.File

$resources:=Folder(Folder("/RESOURCES").platformPath; fk platform path)
$model:=$resources.folder("moonshine-v2-tiny-en")
$transcriber:=cs.Moonshine.Transcriber.new()
$transcriber.TranscribeFile(MS_Path($model.file("test-0.wav")); New object("model"; MS_Path($model); "timeoutSeconds"; 600))

If ($transcriber.WaitForFile(600000))
	$target:=Folder(fk database folder).file("subtitles.srt")
	$target.setText(MS_SRT($transcriber.GetTranscript()); "UTF-8"; Document with LF)
	ALERT($target.getText())
End if

$transcriber.Dispose()
