Route29_EventScript_WaitingMan::
	lock
	faceplayer
	msgbox Route29_EventScript_WaitingMan_Text_0, MSGBOX_YESNO
Route29_EventScript_WaitingMan_3:
	goto_if_unset FLAG_1, Route29_EventScript_WaitingMan_5
	special OtherThing
Route29_EventScript_WaitingMan_2:
	compare VAR_RESULT, 0
	goto_if_ne Route29_EventScript_WaitingMan_3
	release
	return

Route29_EventScript_WaitingMan_5:
	msgbox Route29_EventScript_WaitingMan_Text_1, MSGBOX_YESNO
	goto Route29_EventScript_WaitingMan_2


Route29_EventScript_WaitingMan_Text_0:
	.string "Do you agree to the quest?$"

Route29_EventScript_WaitingMan_Text_1:
	.string "...How about now?$"
