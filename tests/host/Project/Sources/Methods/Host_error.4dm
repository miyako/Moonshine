//%attributes = {"invisible":true}
// HOST_StatusFile / HOST_Phase / HOST_PreviousHandler are process variables set
// by Smoke; declaring them local here would hide them in the nested context.
var $errors : Collection
$errors:=Last errors
If (Value type(HOST_PreviousHandler)=Is text)
	If (HOST_PreviousHandler#"")
		ON ERR CALL(HOST_PreviousHandler; ek local)
	Else
		ON ERR CALL(""; ek local)
	End if
End if
If (Value type(HOST_StatusFile)=Is object)
	HOST_StatusFile.setText(JSON Stringify(New object("success"; False; "finished"; False; "phase"; HOST_Phase; "errors"; $errors)))
End if
QUIT 4D
