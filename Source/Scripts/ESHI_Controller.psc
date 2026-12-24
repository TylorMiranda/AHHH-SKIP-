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

Bool Property EnableSkip = True Auto
Bool Property EnableDebugMessages = False Auto
Int Property MainEnterKey = 28 Auto
Int Property NumpadEnterKey = 156 Auto
Float Property PassOutSeconds = 2.5 Auto

Float Property BlackSeconds = 2.0 Auto
{Shortest time spent fully black.}
Float Property RollCallLimit = 6.0 Auto
{The player wakes after this long even if the roll call has not caught up.}

Int GroupsPlaced = 0
Bool PlayerPlaced = False

Bool Property SkipArmed = False Auto
Bool Property PromptShown = False Auto
Bool Property SkipRequested = False Auto

; Ralof's "Hey, you. You're finally awake." in MQ101Scene1.
Int Property RalofLineAction = 15 AutoReadOnly
; MQ101 sets 15 when the carts start moving and 20 at Helgen's gate.
Int Property StageCartMoving = 15 AutoReadOnly
Int Property StageAtGate = 20 AutoReadOnly
; Roll call phases: 11 waits for Lokir's death, 14 the player walks up, 15 "Who... are you?".
Int Property PhaseLokirDies = 11 AutoReadOnly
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
	RegisterForModEvent("ESHI_SkipClicked", "OnSkipClicked")
	RegisterForModEvent("ESHI_Place", "OnPlace")
	ESHI_Native.ShowPrompt("[Enter]  Skip")
	PromptShown = True
	Report("Skip armed")
EndFunction

Function Disarm()
	If SkipArmed
		SkipArmed = False
		UnregisterForKey(MainEnterKey)
		UnregisterForKey(NumpadEnterKey)
		UnregisterForModEvent("ESHI_SkipClicked")
		ESHI_Native.HidePrompt()
		Report("Skip disarmed")
	EndIf
EndFunction

Event OnKeyDown(Int KeyCode)
	If KeyCode == MainEnterKey || KeyCode == NumpadEnterKey
		RequestSkip()
	EndIf
EndEvent

Event OnSkipClicked(String asEvent, String asArg, Float afArg, Form akSender)
	RequestSkip()
EndEvent

Function RequestSkip()
	If !SkipArmed || SkipRequested || Utility.IsInMenuMode()
		Return
	EndIf
	SkipRequested = True
	Disarm()
	Report("Skip requested")
	RunSkip()
EndFunction

Function RunSkip()
	QF_MQ101_0003372B Intro = MQ101 as QF_MQ101_0003372B
	If !Intro
		Report("MQ101 script not found, skip cancelled")
		Return
	EndIf

	; The ride is wound up while the view goes down, so none of it adds to the black.
	Float Started = Utility.GetCurrentRealTime()
	Game.DisablePlayerControls(True, True, True, True, True, True, True, True)
	ESHI_Native.BeginPassOut(PassOutSeconds)
	Game.FadeOutGame(True, True, PassOutSeconds * 0.3, PassOutSeconds * 0.6)
	Utility.Wait(PassOutSeconds * 0.5)
	RunRideStages(Intro)
	Float Left = PassOutSeconds - (Utility.GetCurrentRealTime() - Started)
	If Left > 0.0
		Utility.Wait(Left)
	EndIf
	; Stays black through a loading screen, which cancels the normal fade.
	HoldBlack.Apply()

	Float BlackAt = Utility.GetCurrentRealTime()
	MoveToPlaza(Intro)
	Report("At the plaza after " + (Utility.GetCurrentRealTime() - BlackAt) + "s")
	; Any extra black goes here. Once the roll call starts, his line is on its way.
	Left = BlackSeconds - (Utility.GetCurrentRealTime() - BlackAt)
	If Left > 0.0
		Utility.Wait(Left)
	EndIf
	RunRollCall(Intro, BlackAt)
	Stop()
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

; Everyone is placed at the same time, in groups, while the player is on the way.
Function MoveToPlaza(QF_MQ101_0003372B Intro)
	GroupsPlaced = 0
	PlayerPlaced = False
	Actor Player = Game.GetPlayer()
	Player.SetVehicle(None)
	Int i = 0
	While i < 4
		SendModEvent("ESHI_Place", "", i)
		i += 1
	EndWhile

	Player.MoveTo(Intro.PlayerMarker5)
	WaitFor3D(Player, 20.0)
	HoldBlack.Apply()
	PlayerPlaced = True

	Float Waited = 0.0
	While GroupsPlaced < 4 && Waited < 4.0
		Utility.Wait(0.05)
		Waited += 0.05
	EndWhile
	If GroupsPlaced < 4
		Report("Only " + GroupsPlaced + " of 4 groups placed in time")
	EndIf

	; Out of the cart seat for certain before the walk to Hadvar.
	Debug.SendAnimationEvent(Player, "IdleForceDefaultState")
	i = 0
	While Player.GetSitState() != 0 && i < 5
		Player.SetVehicle(None)
		Debug.SendAnimationEvent(Player, "IdleForceDefaultState")
		Utility.Wait(0.1)
		i += 1
	EndWhile
	If Player.GetSitState() != 0
		Report("Player still reads as seated: " + Player.GetSitState())
	EndIf
	Player.PlayIdle(BoundIdle)
EndFunction

Event OnPlace(String asEvent, String asArg, Float afGroup, Form akSender)
	QF_MQ101_0003372B Intro = MQ101 as QF_MQ101_0003372B
	Int Group = afGroup as Int
	If Group == 0
		Park(Intro.Alias_CartHorse1, Intro.CartHorse1Marker5, Intro.Alias_Cart1, Intro.Cart1Marker5)
		Park(Intro.Alias_CartHorse2, Intro.CartHorse2Marker5, Intro.Alias_Cart2, Intro.Cart2Marker5)
		Reseat(Intro.Alias_Hadvar, Intro.HadvarMarker5, False)
	ElseIf Group == 1
		Reseat(Intro.Alias_GeneralTullius, Intro.TulliusMarker5, False)
		Reseat(Intro.Alias_ImperialSoldierFort01, Intro.FortGuard1Marker5, False)
		Reseat(Intro.Alias_ImperialSoldier01, Intro.Guard1Marker5, False)
		Reseat(Intro.Alias_ImperialSoldier02, Intro.Guard2Marker5, False)
	ElseIf Group == 2
		Reseat(Intro.Alias_Ulfric, Intro.UlfricMarker5, True)
		If Intro.RalofMarker5
			Reseat(Intro.Alias_Ralof, Intro.RalofMarker5, True)
		Else
			Reseat(Intro.Alias_Ralof, Intro.UlfricMarker5, True, 70.0)
		EndIf
		Reseat(Intro.Alias_Prisoner01, Intro.PrisonerMarker5, True)
	Else
		Reseat(Intro.Alias_StormcloakPrisoner01, Intro.Son1Marker5, True)
		Reseat(Intro.Alias_StormcloakPrisoner02, Intro.Son2Marker5, True)
		Reseat(Intro.Alias_StormcloakPrisoner03, Intro.Son3Marker5, True)
		Reseat(Intro.Alias_StormcloakPrisoner04, Intro.Son4Marker5, True)
	EndIf

	Float Waited = 0.0
	While !PlayerPlaced && Waited < 20.0
		Utility.Wait(0.05)
		Waited += 0.05
	EndWhile

	If Group == 0
		CheckCart(Intro.Alias_Cart1, Intro.Cart1Marker5)
		CheckCart(Intro.Alias_Cart2, Intro.Cart2Marker5)
		Check(Intro.Alias_Hadvar, Intro.HadvarMarker5, False)
	ElseIf Group == 1
		Check(Intro.Alias_GeneralTullius, Intro.TulliusMarker5, False)
		Check(Intro.Alias_ImperialSoldierFort01, Intro.FortGuard1Marker5, False)
	ElseIf Group == 2
		Check(Intro.Alias_Ulfric, Intro.UlfricMarker5, True)
		Check(Intro.Alias_Ralof, Intro.UlfricMarker5, True)
		Check(Intro.Alias_Prisoner01, Intro.PrisonerMarker5, True)
	Else
		Check(Intro.Alias_StormcloakPrisoner01, Intro.Son1Marker5, True)
		Check(Intro.Alias_StormcloakPrisoner02, Intro.Son2Marker5, True)
		Check(Intro.Alias_StormcloakPrisoner03, Intro.Son3Marker5, True)
		Check(Intro.Alias_StormcloakPrisoner04, Intro.Son4Marker5, True)
	EndIf
	GroupsPlaced += 1
EndEvent

Function WaitFor3D(ObjectReference akRef, Float afLimit)
	Float Waited = 0.0
	While !akRef.Is3DLoaded() && Waited < afLimit
		Utility.Wait(0.05)
		Waited += 0.05
	EndWhile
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
	Who.EnableNoWait()
	; MQ101 sets this when an actor has left the cart. Their walking packages check it.
	Who.SetActorValue("Variable01", 1.0)
EndFunction

; Confirms the actor really is there and standing, and does it over if not.
Function Check(ReferenceAlias akAlias, ObjectReference akMarker, Bool abBound)
	Actor Who = akAlias.GetActorRef()
	If !Who || !akMarker
		Return
	EndIf
	WaitFor3D(Who, 1.0)
	If Who.IsDisabled() || Who.GetSitState() != 0 || Who.GetDistance(akMarker) > 600.0
		Report("Placing again: " + akAlias)
		Reseat(akAlias, akMarker, abBound)
		WaitFor3D(Who, 1.0)
	EndIf
	If abBound
		Who.PlayIdle(BoundIdle)
	EndIf
EndFunction

Function Park(ReferenceAlias akHorse, ObjectReference akHorseMarker, ReferenceAlias akCart, ObjectReference akCartMarker)
	If akHorse.TryToMoveTo(akHorseMarker)
		akHorse.GetActorRef().SetDontMove(True)
	EndIf
	akCart.TryToMoveTo(akCartMarker)
EndFunction

Function CheckCart(ReferenceAlias akCart, ObjectReference akMarker)
	ObjectReference Cart = akCart.GetReference()
	If Cart
		WaitFor3D(Cart, 1.0)
		If Cart.GetDistance(akMarker) > 150.0
			Cart.MoveTo(akMarker)
		EndIf
		If Cart.Is3DLoaded()
			Cart.SetMotionType(Cart.Motion_Keyframed)
		EndIf
	EndIf
EndFunction

Function Settle(ReferenceAlias akAlias)
	Actor Who = akAlias.GetActorRef()
	If Who && !Who.IsDead()
		Who.MoveToPackageLocation()
	EndIf
EndFunction

Function RunRollCall(QF_MQ101_0003372B Intro, Float afBlackAt)
	Report("Roll call cut, changes: " + ESHI_Native.ShortenScene(RollCall, PhaseWalkUp))
	MQ101.SetStage(70)

	Actor Lokir = Intro.Alias_Prisoner01.GetActorRef()
	Bool Awake = False
	Float Began = Utility.GetCurrentRealTime()
	Float Passed = 0.0
	Int LastPhase = -2
	Int Phase = ESHI_Native.GetScenePhase(RollCall)
	While Phase <= PhaseWhoAreYou && Passed < 60.0 && !MQ101.GetStageDone(75)
		If Phase < PhaseWalkUp
			; Repeated in case a save made during the skip was loaded, which drops the cut.
			ESHI_Native.ShortenScene(RollCall, PhaseWalkUp)
		EndIf
		If Phase != LastPhase
			Report("Roll call phase " + Phase + " at " + Passed + "s")
			LastPhase = Phase
		EndIf
		If Phase == PhaseLokirDies && !Lokir.IsDead()
			; His run ends in his death. Put him at the end of it.
			Lokir.MoveToPackageLocation()
			Lokir.Kill()
		EndIf
		If !Awake && (Phase >= PhaseWalkUp || Passed > RollCallLimit)
			Awake = True
			Settle(Intro.Alias_Ulfric)
			Settle(Intro.Alias_Ralof)
			Settle(Intro.Alias_StormcloakPrisoner01)
			Settle(Intro.Alias_StormcloakPrisoner02)
			Settle(Intro.Alias_StormcloakPrisoner04)
			WakeUp(afBlackAt)
		EndIf
		Utility.Wait(0.05)
		Passed = Utility.GetCurrentRealTime() - Began
		Phase = ESHI_Native.GetScenePhase(RollCall)
	EndWhile

	ESHI_Native.RestoreScene()
	If !Awake
		WakeUp(afBlackAt)
	EndIf
	Report("Skip finished at phase " + LastPhase)
EndFunction

Function WakeUp(Float afBlackAt)
	Report("Waking after " + (Utility.GetCurrentRealTime() - afBlackAt) + "s black")
	; Make sure the normal fade is black before the hold is lifted, then bring both back.
	Game.FadeOutGame(True, True, 0.0, 0.01)
	Utility.Wait(0.05)
	ESHI_Native.EndPassOut(1.2)
	HoldBlack.Remove()
	Game.FadeOutGame(False, True, 0.0, 1.5)
EndFunction

Function Report(String asText)
	ESHI_Native.Log(asText)
	If EnableDebugMessages
		Debug.Notification("AHHH SKIP!: " + asText)
	EndIf
EndFunction
