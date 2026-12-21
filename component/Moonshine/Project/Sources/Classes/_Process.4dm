Function quote($argument : Text)->$quoted : Text
	var $i; $slashes; $j : Integer
	var $character : Text
	$quoted:="\""
	$slashes:=0
	For ($i; 1; Length($argument))
		$character:=Substring($argument; $i; 1)
		If (Is Windows)
			Case of
				: ($character="\\")
					$slashes+=1
				: ($character="\"")
					For ($j; 1; (2*$slashes)+1)
						$quoted+="\\"
					End for
					$quoted+="\""
					$slashes:=0
				Else
					For ($j; 1; $slashes)
						$quoted+="\\"
					End for
					$quoted+=$character
					$slashes:=0
			End case
		Else
			If (($character="\\") | ($character="\""))
				$quoted+="\\"
			End if
			$quoted+=$character
		End if
	End for
	For ($j; 1; 2*$slashes)
		$quoted+="\\"
	End for
	$quoted+="\""

// Build the quoted command line without launching anything, so both the
// one-shot and the session launcher share one argument-quoting implementation.
Function command($file : 4D.File; $arguments : Collection)->$result : Object
	var $command; $argument : Text
	var $value : Variant
	If (($file=Null) | ($arguments=Null))
		return New object("ok"; False; "error"; New object("code"; "invalid_argument"; "message"; "Executable File and arguments Collection are required"))
	End if
	$command:=This.quote($file.path)
	For each ($value; $arguments)
		If ((Value type($value)#Is text) & (Value type($value)#Is object))
			return New object("ok"; False; "error"; New object("code"; "invalid_argument"; "message"; "Arguments must be Text, File or Folder"))
		End if
		Case of
			: (Value type($value)=Is text)
				$argument:=$value
			: (OB Instance of($value; 4D.File))
				$argument:=File($value.platformPath; fk platform path).path
				If (Is Windows)
					$argument:=$value.platformPath
				End if
			: (OB Instance of($value; 4D.Folder))
				$argument:=Folder($value.platformPath; fk platform path).path
				If (Is Windows)
					$argument:=$value.platformPath
				End if
			Else
				return New object("ok"; False; "error"; New object("code"; "invalid_argument"; "message"; "Arguments must be Text, File or Folder"))
		End case
		If (Position(Char(0); $argument; *)>0)
			return New object("ok"; False; "error"; New object("code"; "invalid_argument"; "message"; "NUL is not permitted in process arguments"))
		End if
		$command+=" "+This.quote($argument)
	End for each
	return New object("ok"; True; "command"; $command)

Function execute($file : 4D.File; $arguments : Collection)->$result : Object
	var $previous : Text
	var $launchErrors : Collection
	var CLI_LastErrors : Collection
	var $worker : 4D.SystemWorker
	var $paused : Integer
	var $prepared : Object
	$prepared:=This.command($file; $arguments)
	If (Not($prepared.ok))
		return $prepared
	End if
	$previous:=Method called on error(ek local)
	CLI_LastErrors:=Null
	ON ERR CALL("_CaptureError"; ek local)
	$worker:=4D.SystemWorker.new($prepared.command; New object("dataType"; "text"; "encoding"; "UTF-8"; "hideWindow"; True; "timeout"; 30; "currentDirectory"; $file.parent))
	ON ERR CALL($previous; ek local)
	$launchErrors:=CLI_LastErrors
	CLI_LastErrors:=Null
	If ($worker=Null)
		return New object("ok"; False; "error"; New object("code"; "launch_failed"; "message"; "4D could not create the system worker"; "details"; $launchErrors))
	End if
	$worker.closeInput()
	$worker.wait()
	// The engine can publish a worker's termination status just after wait()
	// returns for a process that exits immediately after its last write. Re-read
	// the status for a bounded time so a successful run is not reported as
	// process_terminated; a really killed or timed-out process keeps a Null
	// exit code and still fails the checks below.
	$paused:=0
	While (($worker.exitCode=Null) & ($paused<20))
		DELAY PROCESS(Current process; 6)
		$paused:=$paused+1
	End while
	$result:=New object("ok"; False; "stdout"; $worker.response; "stderr"; $worker.responseError; "exitCode"; $worker.exitCode)
	Case of
		: ($worker.errors#Null)
			$result.error:=New object("code"; "process_error"; "message"; "System worker execution failed"; "details"; $worker.errors)
		: ($worker.exitCode=Null)
			$result.error:=New object("code"; "process_terminated"; "message"; "Process did not exit normally (including timeout)")
		: ($worker.exitCode#0)
			$result.error:=New object("code"; "cli_error"; "message"; $worker.responseError)
		Else
			$result.ok:=True
	End case

// Launch a long-running session without waiting for termination. The caller
// owns the worker, pumps its callbacks and terminates it explicitly.
Function start($file : 4D.File; $arguments : Collection; $options : Object)->$result : Object
	var $previous : Text
	var $launchErrors : Collection
	var CLI_LastErrors : Collection
	var $worker : 4D.SystemWorker
	var $settings : Object
	var $prepared : Object
	$prepared:=This.command($file; $arguments)
	If (Not($prepared.ok))
		return $prepared
	End if
	If ($options=Null)
		$options:=New object
	End if
	$settings:=New object("dataType"; "text"; "encoding"; "UTF-8"; "hideWindow"; True; "currentDirectory"; $file.parent)
	If (Value type($options.timeoutSeconds)=Is real)
		$settings.timeout:=$options.timeoutSeconds
	End if
	If (OB Instance of($options.onData; 4D.Function))
		$settings.onData:=$options.onData
	End if
	If (OB Instance of($options.onDataError; 4D.Function))
		$settings.onDataError:=$options.onDataError
	End if
	If (OB Instance of($options.onTerminate; 4D.Function))
		$settings.onTerminate:=$options.onTerminate
	End if
	If (OB Instance of($options.onError; 4D.Function))
		$settings.onError:=$options.onError
	End if
	$previous:=Method called on error(ek local)
	CLI_LastErrors:=Null
	ON ERR CALL("_CaptureError"; ek local)
	$worker:=4D.SystemWorker.new($prepared.command; $settings)
	ON ERR CALL($previous; ek local)
	$launchErrors:=CLI_LastErrors
	CLI_LastErrors:=Null
	If ($worker=Null)
		return New object("ok"; False; "error"; New object("code"; "launch_failed"; "message"; "4D could not create the system worker"; "details"; $launchErrors))
	End if
	return New object("ok"; True; "worker"; $worker)

// Write one control line to the session's stdin. The protocol is line
// delimited, so the terminating LF is part of the message.
Function postMessage($worker : 4D.SystemWorker; $message : Text)->$ok : Boolean
	If ($worker=Null)
		return False
	End if
	If (Position(Char(10); $message; *)=0)
		$message+="\n"
	End if
	$worker.postMessage($message)
	$ok:=True

// Terminate a worker and wait a bounded time for the process to disappear.
Function terminate($worker : 4D.SystemWorker; $timeoutMS : Integer)->$ok : Boolean
	var $ticks; $limit : Integer
	If ($worker=Null)
		return True
	End if
	var $previous : Text
	$previous:=Method called on error(ek local)
	ON ERR CALL("_CaptureError"; ek local)
	$worker.terminate()
	ON ERR CALL($previous; ek local)
	// DELAY PROCESS waits in ticks (1/60 s), not milliseconds.
	$ticks:=0
	$limit:=(($timeoutMS*60)\1000)+1
	While (($worker.exitCode=Null) & ($ticks<$limit))
		DELAY PROCESS(Current process; 1)
		$ticks:=$ticks+1
	End while
	var $status : Integer
	$status:=Value type($worker.exitCode)
	$ok:=(($status=Is real) | ($status=Is longint))
