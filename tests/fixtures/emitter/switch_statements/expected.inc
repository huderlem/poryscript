MyScript::
	goto MyScript_2

MyScript_1:
	release
	return

MyScript_2:
	goto MyScript_4

MyScript_3:
	goto MyScript_6

MyScript_4:
	compare VAR_2, 2
	goto_if_eq MyScript_3
	goto MyScript_1

MyScript_5:
	afterswitch
	goto MyScript_2

MyScript_6:
	switch VAR_1
	case 6, MyScript_7
	case 5, MyScript_7
	case 0, MyScript_8
	case 72, MyScript_9
	case 1, MyScript_10
	case 2, MyScript_10
MyScript_7:
	messagedefault
	goto MyScript_5

MyScript_8:
	goto MyScript_13

MyScript_9:
	goto MyScript_14

MyScript_10:
	message1
	messagedefault
	goto MyScript_5

MyScript_11:
	message0
	goto MyScript_5

MyScript_12:
	delay 5
	goto MyScript_11

MyScript_13:
	goto_if_set FLAG_1, MyScript_12
	goto MyScript_11

MyScript_14:
	switch VAR_5
	case 434, MyScript_15
	case 2, MyScript_15
	goto MyScript_16

MyScript_15:
	secondfirst
	goto MyScript_19

MyScript_16:
	seconddefault
	goto MyScript_2

MyScript_17:
	foo
	goto MyScript_5

MyScript_18:
	goto MyScript_5

MyScript_19:
	goto_if_unset FLAG_TEMP_1, MyScript_18
	goto MyScript_17

