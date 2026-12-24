Scriptname ESHI_Controller extends Quest
{AHHH SKIP! controller. Offers the skip once Ralof finishes his first line. On Enter the
player passes out, everyone is taken to the plaza in Helgen, and our cut of the roll call
runs up to Hadvar's "Who... are you?". Bethesda's records are read, never edited.}

Quest Property MQ101 Auto
{Skyrim.esm 0003372B}
Scene Property OpeningScene Auto
{MQ101Scene1, Skyrim.esm 000BECD4}
Scene Property RollCall Auto
{MQ101Scene4, Skyrim.esm 000CD68E}
Idle Property BoundIdle Auto
{OffsetBoundStandingStart, Skyrim.esm 000B600A}
ImageSpaceModifier Property HoldBlack Auto
{FadeToBlackHoldImod, Skyrim.esm 000F756E}
SoundCategory Property MasterSound Auto
{Skyrim.esm 000EB803}

Bool Property EnableSkip = True Auto
Bool Property EnableDebugMessages = False Auto
Int Property MainEnterKey = 28 Auto
Int Property NumpadEnterKey = 156 Auto
Float Property PassOutSeconds = 2.5 Auto

Bool Property SkipArmed = False Auto
Bool Property PromptShown = False Auto
Bool Property SkipRequested = False Auto

; Ralof's "Hey, you. You're finally awake." in MQ101Scene1.
Int Property RalofLineAction = 15 AutoReadOnly
; MQ101 sets 15 when the carts start moving and 20 at Helgen's gate.
Int Property StageCartMoving = 15 AutoReadOnly
Int Property StageAtGate = 20 AutoReadOnly
; Roll call phases: 8 Lokir runs, 11 he is dead, 13 "You there. Step forward.",
; 14 the player walks up, 15 "Who... are you?".
Int Property PhaseLokirRuns = 8 AutoReadOnly
Int Property PhaseStepForward = 13 AutoReadOnly
Int Property PhaseWalkUp = 14 AutoReadOnly
Int Property PhaseWhoAreYou = 15 AutoReadOnly

Event OnInit()
	If EnableSkip
		RegisterForSingleUpdate(1.0)
	EndIf
EndEvent

Event OnUpdate()
	If SkipRequested
		Return
	EndIf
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
	ESHI_Native.ShowPrompt("[Enter]  Skip")
	PromptShown = True
	Report("Skip armed")
EndFunction

Function Disarm()
	If SkipArmed
		SkipArmed = False
		UnregisterForKey(MainEnterKey)
		UnregisterForKey(NumpadEnterKey)
		ESHI_Native.HidePrompt()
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
		RunSkip()
	EndIf
EndEvent

Function RunSkip()
	QF_MQ101_0003372B Intro = MQ101 as QF_MQ101_0003372B
	If !Intro
		Report("MQ101 script not found, skip cancelled")
		Return
	EndIf

	PassOut()
	Report("Black, moving to the plaza")
	RunRideStages(Intro)
	MoveToPlaza(Intro)
	Report("At the plaza")
	RunRollCall(Intro)
	Stop()
EndFunction

Function PassOut()
	Game.DisablePlayerControls(True, True, True, True, True, True, True, True)
	ESHI_Native.BeginPassOut(PassOutSeconds)
	Game.FadeOutGame(True, True, PassOutSeconds * 0.3, PassOutSeconds * 0.6)
	Int i = 9
	While i >= 0
		Utility.Wait(PassOutSeconds / 10.0)
		MasterSound.SetVolume(i / 10.0)
		i -= 1
	EndWhile
	; Stays black through a loading screen, which cancels the normal fade.
	HoldBlack.Apply()
	Utility.Wait(0.2)
EndFunction

; The stages the ride would have set on the way in, in order, so each one's own setup runs.
Function RunRideStages(QF_MQ101_0003372B Intro)
	MQ101.SetStage(20)
	MQ101.SetStage(22)
	MQ101.SetStage(25)
	MQ101.SetStage(26)
	MQ101.SetStage(30)
	MQ101.SetStage(35)
	Utility.Wait(0.2)
	OpeningScene.Stop()
	Intro.Scene3.Stop()
	Intro.IntoTorriScene.Stop()
	MQ101.SetStage(28)
	MQ101.SetStage(37)
	MQ101.SetStage(40)
	Sound.StopInstance((MQ101 as MQ101QuestScript).CartSoundInstanceID)
EndFunction

Function MoveToPlaza(QF_MQ101_0003372B Intro)
	Actor Player = Game.GetPlayer()
	Player.SetVehicle(None)
	Player.MoveTo(Intro.PlayerMarker5)
	Float Waited = 0.0
	While !Player.Is3DLoaded() && Waited < 20.0
		Utility.Wait(0.25)
		Waited += 0.25
	EndWhile
	HoldBlack.Apply()
	Debug.SendAnimationEvent(Player, "IdleForceDefaultState")

	; Horses and carts, parked where the ride ends.
	Park(Intro.Alias_CartHorse1, Intro.CartHorse1Marker5)
	Park(Intro.Alias_CartHorse2, Intro.CartHorse2Marker5)
	Intro.Alias_Cart1.TryToMoveTo(Intro.Cart1Marker5)
	Intro.Alias_Cart2.TryToMoveTo(Intro.Cart2Marker5)

	Reseat(Intro.Alias_GeneralTullius, Intro.TulliusMarker5, False)
	Reseat(Intro.Alias_Hadvar, Intro.HadvarMarker5, False)
	Reseat(Intro.Alias_ImperialSoldierFort01, Intro.FortGuard1Marker5, False)
	Reseat(Intro.Alias_ImperialSoldier01, Intro.Guard1Marker5, False)
	Reseat(Intro.Alias_ImperialSoldier02, Intro.Guard2Marker5, False)
	Reseat(Intro.Alias_Ulfric, Intro.UlfricMarker5, True)
	If Intro.RalofMarker5
		Reseat(Intro.Alias_Ralof, Intro.RalofMarker5, True)
	Else
		Reseat(Intro.Alias_Ralof, Intro.UlfricMarker5, True, 70.0)
	EndIf
	Reseat(Intro.Alias_Prisoner01, Intro.PrisonerMarker5, True)
	Reseat(Intro.Alias_StormcloakPrisoner01, Intro.Son1Marker5, True)
	Reseat(Intro.Alias_StormcloakPrisoner02, Intro.Son2Marker5, True)
	Reseat(Intro.Alias_StormcloakPrisoner03, Intro.Son3Marker5, True)
	Reseat(Intro.Alias_StormcloakPrisoner04, Intro.Son4Marker5, True)
	Utility.Wait(1.0)

	Freeze(Intro.Alias_Cart1)
	Freeze(Intro.Alias_Cart2)
	Bind(Intro.Alias_Ulfric)
	Bind(Intro.Alias_Ralof)
	Bind(Intro.Alias_Prisoner01)
	Bind(Intro.Alias_StormcloakPrisoner01)
	Bind(Intro.Alias_StormcloakPrisoner02)
	Bind(Intro.Alias_StormcloakPrisoner03)
	Bind(Intro.Alias_StormcloakPrisoner04)
	Player.PlayIdle(BoundIdle)
EndFunction

; Taking an actor out and back clears the seat, the horse and the pose in one go.
Function Reseat(ReferenceAlias akAlias, ObjectReference akMarker, Bool abWasSeated, Float afOffset = 0.0)
	Actor Who = akAlias.GetActorRef()
	If !Who || !akMarker
		Report("Could not place " + akAlias)
		Return
	EndIf
	If abWasSeated
		Who.SetVehicle(None)
	EndIf
	Who.Disable()
	Who.MoveTo(akMarker, afOffset)
	Who.Enable()
	; MQ101 sets this when an actor has left the cart. Their walking packages check it.
	Who.SetActorValue("Variable01", 1.0)
	Who.EvaluatePackage()
EndFunction

Function Park(ReferenceAlias akHorse, ObjectReference akMarker)
	If akHorse.TryToMoveTo(akMarker)
		akHorse.GetActorRef().SetDontMove(True)
	EndIf
EndFunction

Function Freeze(ReferenceAlias akCart)
	ObjectReference Cart = akCart.GetReference()
	If Cart && Cart.Is3DLoaded()
		Cart.SetMotionType(Cart.Motion_Keyframed)
	EndIf
EndFunction

Function Bind(ReferenceAlias akAlias)
	Actor Who = akAlias.GetActorRef()
	If Who && Who.Is3DLoaded()
		Who.PlayIdle(BoundIdle)
	EndIf
EndFunction

Function Settle(ReferenceAlias akAlias)
	Actor Who = akAlias.GetActorRef()
	If Who && !Who.IsDead()
		Who.MoveToPackageLocation()
	EndIf
EndFunction

Function RunRollCall(QF_MQ101_0003372B Intro)
	Report("Lines and timers cut: " + ESHI_Native.ShortenScene(RollCall, PhaseStepForward))
	MQ101.SetStage(70)

	Bool LokirSent = False
	Bool Settled = False
	Bool Awake = False
	Float Waited = 0.0
	Float LokirWait = 0.0
	Int LastPhase = -2
	Actor Lokir = Intro.Alias_Prisoner01.GetActorRef()
	Int Phase = ESHI_Native.GetScenePhase(RollCall)
	While Phase <= PhaseWhoAreYou && Waited < 60.0 && !MQ101.GetStageDone(75)
		; Repeated in case a save made during the skip was loaded, which drops the cut.
		ESHI_Native.ShortenScene(RollCall, PhaseStepForward)
		If Phase != LastPhase
			Report("Roll call phase " + Phase)
			LastPhase = Phase
		EndIf
		If Phase >= PhaseLokirRuns && Phase < PhaseStepForward
			; Lokir's own run ends in his death. Put him at the end of it.
			If !LokirSent
				LokirSent = True
				Lokir.MoveToPackageLocation()
			EndIf
			LokirWait += 0.1
			If LokirWait > 5.0 && !Lokir.IsDead()
				Report("Lokir did not finish his run, ending it")
				Lokir.Kill()
			EndIf
		EndIf
		If Phase >= PhaseStepForward && !Settled
			Settled = True
			Settle(Intro.Alias_Ulfric)
			Settle(Intro.Alias_Ralof)
			Settle(Intro.Alias_StormcloakPrisoner01)
			Settle(Intro.Alias_StormcloakPrisoner02)
			Settle(Intro.Alias_StormcloakPrisoner04)
		EndIf
		If Phase >= PhaseWalkUp && !Awake
			Awake = True
			WakeUp()
		EndIf
		Utility.Wait(0.1)
		Waited += 0.1
		Phase = ESHI_Native.GetScenePhase(RollCall)
	EndWhile

	ESHI_Native.RestoreScene()
	If !Awake
		Report("Roll call stalled at phase " + LastPhase)
		WakeUp()
	EndIf
	Report("Skip finished")
EndFunction

Function WakeUp()
	ESHI_Native.EndPassOut()
	; Make sure the normal fade is black before the hold is lifted, then bring both back.
	Game.FadeOutGame(True, True, 0.0, 0.01)
	Utility.Wait(0.05)
	HoldBlack.Remove()
	Game.FadeOutGame(False, True, 0.0, 1.5)
	Int i = 1
	While i <= 10
		MasterSound.SetVolume(i / 10.0)
		Utility.Wait(0.08)
		i += 1
	EndWhile
EndFunction

Function Report(String asText)
	ESHI_Native.Log(asText)
	If EnableDebugMessages
		Debug.Notification("AHHH SKIP!: " + asText)
	EndIf
EndFunction
