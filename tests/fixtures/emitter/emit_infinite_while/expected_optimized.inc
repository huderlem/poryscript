MyScript::
	header
MyScript_2:
	firstinwhile
	goto_if_set FLAG_1, MyScript_5
	goto_if_set FLAG_2, MyScript_6
	footer
	goto MyScript_2

MyScript_1:
	release
	return

MyScript_5:
	goto MyScript_2

MyScript_6:
MyScript_10:
	otherloop
	goto_if_set FLAG_3, MyScript_12
	goto MyScript_10

MyScript_9:
	aftersecond
	goto MyScript_1

MyScript_12:
	goto MyScript_9

