MyScript::
	switch VAR_1
	case 1, MyScript_3
MyScript_1:
	second
	goto_if_set FLAG_1, MyScript_5
MyScript_4:
	return

MyScript_3:
	foo
	goto MyScript_1

MyScript_5:
MyScript_8:
	goto_if_set FLAG_2, MyScript_9
	goto MyScript_4

MyScript_9:
	loopstart
	goto MyScript_8

