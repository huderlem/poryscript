MyScript::
MyScript_2:
	compare VAR_2, 2
	goto_if_eq MyScript_3
	release
	return

MyScript_3:
	switch VAR_1
	case 6, MyScript_7
	case 5, MyScript_7
	case 0, MyScript_8
	case 72, MyScript_9
	case 1, MyScript_10
	case 2, MyScript_10
MyScript_7:
	messagedefault
MyScript_5:
	afterswitch
	goto MyScript_2

MyScript_8:
	goto_if_set FLAG_1, MyScript_12
MyScript_11:
	message0
	goto MyScript_5

MyScript_9:
	switch VAR_5
	case 434, MyScript_15
	case 2, MyScript_15
	seconddefault
	goto MyScript_2

MyScript_10:
	message1
	messagedefault
	goto MyScript_5

MyScript_12:
	delay 5
	goto MyScript_11

MyScript_15:
	secondfirst
	goto_if_unset FLAG_TEMP_1, MyScript_18
	foo
	goto MyScript_5

MyScript_18:
	goto MyScript_5

