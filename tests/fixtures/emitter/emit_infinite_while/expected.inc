MyScript::
	header
	goto MyScript_2

MyScript_1:
	release
	return

MyScript_2:
	firstinwhile
	goto MyScript_8

MyScript_4:
	footer
	goto MyScript_2

MyScript_5:
	goto MyScript_2

MyScript_6:
	goto MyScript_10

MyScript_7:
	goto_if_set FLAG_2, MyScript_6
	goto MyScript_4

MyScript_8:
	goto_if_set FLAG_1, MyScript_5
	goto MyScript_7

MyScript_9:
	aftersecond
	goto MyScript_1

MyScript_10:
	otherloop
	goto MyScript_13

MyScript_12:
	goto MyScript_9

MyScript_13:
	goto_if_set FLAG_3, MyScript_12
	goto MyScript_10

