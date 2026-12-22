// MS_Path: the text path the CLI expects, for a 4D.File or 4D.Folder
#DECLARE($item : Object)->$path : Text
If (Is Windows)
	$path:=$item.platformPath
Else
	$path:=$item.path
End if
// A folder path ends with a separator, which moonshine-cli 1.0 rejects
If (($path[[Length($path)]]="/") | ($path[[Length($path)]]="\\"))
	$path:=Substring($path; 1; Length($path)-1)
End if
