MyScript::
	getpartysize
	compare VAR_SIZE, 3
	goto_if_eq MyScript_2
	specialvar VAR_SPECIAL, DoThing
	compare VAR_SPECIAL, 0
	goto_if_eq MyScript_4
MyScript_1:
	getpartysize
	switch VAR_SIZE
	case 2, MyScript_10
MyScript_8:
	specialvar VAR_SPECIAL, DoOtherThing, MyScript_Text_1
	switch VAR_SPECIAL
	case 4, MyScript_12
	return

MyScript_2:
	first
	goto MyScript_1

MyScript_3:
	second
	goto MyScript_1

MyScript_4:
	dotext MyScript_Text_0
	compare VAR_1, 0
	goto_if_eq MyScript_3
	goto MyScript_1

MyScript_10:
	third
	goto MyScript_8

MyScript_12:
	fourth
	return


MyScript_Text_0:
	.string "Wow, text!$"

MyScript_Text_1:
	.string "with text$"
