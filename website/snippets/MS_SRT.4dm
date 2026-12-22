// MS_SRT: turn transcript segments into a SubRip (.srt) document
#DECLARE($segments : Collection)->$srt : Text
var $segment : Object
var $stamps : Collection
var $seconds : Real
var $ms; $i : Integer

For each ($segment; $segments)
	$i+=1
	$stamps:=New collection
	For each ($seconds; New collection($segment.start; $segment.end))
		$ms:=Round($seconds*1000; 0)
		$stamps.push(String($ms\3600000; "00")+":"+String(($ms\60000)%60; "00")+":"+String(($ms\1000)%60; "00")+","+String($ms%1000; "000"))
	End for each
	$srt+=String($i)+"\n"+$stamps.join(" --> ")+"\n"+$segment.text+"\n\n"
End for each
