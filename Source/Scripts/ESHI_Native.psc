Scriptname ESHI_Native Hidden
{Functions provided by AHHHSkip.dll.}

Function ShowPrompt(String asText) Global Native
Function HidePrompt() Global Native
Function BeginPassOut(Float afSeconds) Global Native
; Straightens the view and brings the sound back over the given time.
Function EndPassOut(Float afSeconds) Global Native
; Cuts lines and timers that end before the given phase. Memory only. Returns how many were cut.
Int Function ShortenScene(Scene akScene, Int aiFirstKeptPhase) Global Native
Function RestoreScene() Global Native
; Current phase, or -1 when the scene is not playing.
Int Function GetScenePhase(Scene akScene) Global Native
Function Log(String asText) Global Native
