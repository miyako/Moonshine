// MS_Live: record from the microphone for ten seconds
var $model : 4D.Folder
var $transcriber : cs.Moonshine.Transcriber
var $options : Object

$model:=Folder(Folder("/RESOURCES").platformPath; fk platform path).folder("moonshine-v2-tiny-en")
$transcriber:=cs.Moonshine.Transcriber.new()

// timeoutSeconds bounds the whole session; the default is only 30
$options:=New object("model"; MS_Path($model); "vad"; "energy"; "timeoutSeconds"; 3600)

If ($transcriber.Start($options))
	DELAY PROCESS(Current process; 600)  // speak now (600 ticks = 10 s)
	$transcriber.Stop()  // the transcript is delivered here
	ALERT($transcriber.GetTranscript().extract("text").join("\n"))
Else
	ALERT($transcriber.GetLastError().message)
End if

$transcriber.Dispose()
