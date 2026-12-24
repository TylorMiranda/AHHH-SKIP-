Scriptname ESHI_Controller extends Quest
{AHHH SKIP! controller. Watches MQ101's opening scene, arms the skip once Ralof
finishes his first line, and records an Enter press as a skip request.
Reads vanilla records only. It does not edit any of them.}

Quest Property MQ101 Auto
{Skyrim.esm 0003372B}
Scene Property OpeningScene Auto
{MQ101Scene1, Skyrim.esm 000BECD4}
Message Property SkipPrompt Auto
{The on-screen "press Enter" prompt}

Bool Property EnableSkip = True Auto
Bool Property EnableDebugMessages = True Auto
Int Property MainEnterKey = 28 Auto
Int Property NumpadEnterKey = 156 Auto

Bool Property SkipArmed = False Auto
Bool Property PromptShown = False Auto
Bool Property SkipRequested = False Auto

; Index of Ralof's "Hey, you. You're finally awake." action in MQ101Scene1.
Int Property RalofLineAction = 15 AutoReadOnly
; MQ101 sets 15 when the carts start moving and 20 when they reach Helgen's gate.
Int Property StageCartMoving = 15 AutoReadOnly
Int Property StageAtGate = 20 AutoReadOnly

Event OnInit()
	If EnableSkip
		RegisterForSingleUpdate(1.0)
	EndIf
EndEvent

Event OnUpdate()
	If SkipRequested
		Return
	EndIf
	; Past the ride, or a save where the intro is long over.
	If MQ101.GetStage() >= StageAtGate || MQ101.IsCompleted()
		Disarm()
		Stop()
		Return
	EndIf
	If !MQ101.GetStageDone(StageCartMoving)
		RegisterForSingleUpdate(2.0)
		Return
	EndIf
	If !SkipArmed && OpeningScene.IsPlaying() && OpeningScene.IsActionComplete(RalofLineAction)
		Arm()
	EndIf
	RegisterForSingleUpdate(0.25)
EndEvent

Function Arm()
	SkipArmed = True
	RegisterForKey(MainEnterKey)
	RegisterForKey(NumpadEnterKey)
	SkipPrompt.ShowAsHelpMessage("Activate", 6.0, 20.0, 3)
	PromptShown = True
	Report("Skip armed")
EndFunction

Function Disarm()
	If SkipArmed
		SkipArmed = False
		UnregisterForKey(MainEnterKey)
		UnregisterForKey(NumpadEnterKey)
		Message.ResetHelpMessage("Activate")
		Report("Skip disarmed")
	EndIf
EndFunction

Event OnKeyDown(Int KeyCode)
	If !SkipArmed || SkipRequested || Utility.IsInMenuMode()
		Return
	EndIf
	If KeyCode == MainEnterKey || KeyCode == NumpadEnterKey
		SkipRequested = True
		Disarm()
		Report("Skip requested")
		; The transition to Hadvar's "Who... are you?" starts here. Not built yet.
	EndIf
EndEvent

Function Report(String asText)
	Debug.Trace("[AHHH SKIP!] " + asText)
	If EnableDebugMessages
		Debug.Notification("AHHH SKIP!: " + asText)
	EndIf
EndFunction
