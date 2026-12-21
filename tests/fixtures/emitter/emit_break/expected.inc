MyScript::
	goto MyScript_2

MyScript_1:
	release
	return

MyScript_2:
	goto MyScript_4

MyScript_3:
	first
	goto MyScript_7

MyScript_4:
	compare_var_to_value VAR_1, 5
	goto_if_lt MyScript_3
	goto MyScript_1

MyScript_5:
	goto MyScript_11

MyScript_6:
	goto MyScript_8

MyScript_7:
	goto MyScript_14

MyScript_8:
	goto_if_unset FLAG_2, MyScript_7
	goto MyScript_5

MyScript_9:
	lastinwhile
	goto MyScript_2

MyScript_10:
	goto MyScript_2

MyScript_11:
	goto_if_set FLAG_3, MyScript_10
	goto MyScript_9

MyScript_12:
	last
	goto MyScript_6

MyScript_13:
	stuff
	before
	goto MyScript_5

MyScript_14:
	goto_if_set FLAG_1, MyScript_13
	goto MyScript_12

