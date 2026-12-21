Route29_EventScript_WaitingMan::
	lock
	faceplayer
	msgbox Route29_EventScript_WaitingMan_Text_0, MSGBOX_YESNO
	goto Route29_EventScript_WaitingMan_3

Route29_EventScript_WaitingMan_1:
	release
	return

Route29_EventScript_WaitingMan_2:
	goto Route29_EventScript_WaitingMan_4

Route29_EventScript_WaitingMan_3:
	goto Route29_EventScript_WaitingMan_7

Route29_EventScript_WaitingMan_4:
	compare VAR_RESULT, 0
	goto_if_ne Route29_EventScript_WaitingMan_3
	goto Route29_EventScript_WaitingMan_1

Route29_EventScript_WaitingMan_5:
	msgbox Route29_EventScript_WaitingMan_Text_1, MSGBOX_YESNO
	goto Route29_EventScript_WaitingMan_2

Route29_EventScript_WaitingMan_6:
	special OtherThing
	goto Route29_EventScript_WaitingMan_2

Route29_EventScript_WaitingMan_7:
	goto_if_unset FLAG_1, Route29_EventScript_WaitingMan_5
	goto Route29_EventScript_WaitingMan_6


Route29_EventScript_WaitingMan_Text_0:
	.string "Do you agree to the quest?$"

Route29_EventScript_WaitingMan_Text_1:
	.string "...How about now?$"
