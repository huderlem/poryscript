MyScript::
	goto MyScript_2

MyScript_1:
	second
	goto MyScript_6

MyScript_2:
	switch VAR_1
	case 1, MyScript_3
	goto MyScript_1

MyScript_3:
	foo
	goto MyScript_1

MyScript_4:
	goto MyScript_7

MyScript_5:
	goto MyScript_8

MyScript_6:
	goto_if_set FLAG_1, MyScript_5
	goto MyScript_4

MyScript_7:
	return

MyScript_8:
	goto MyScript_10

MyScript_9:
	loopstart
	goto MyScript_11

MyScript_10:
	goto_if_set FLAG_2, MyScript_9
	goto MyScript_4

MyScript_11:
	goto MyScript_8

