MyScript::
MyScript_2:
	compare_var_to_value VAR_1, 5
	goto_if_lt MyScript_3
	release
	return

MyScript_3:
	first
MyScript_7:
	goto_if_set FLAG_1, MyScript_13
	last
	goto_if_unset FLAG_2, MyScript_7
MyScript_5:
	goto_if_set FLAG_3, MyScript_10
	lastinwhile
	goto MyScript_2

MyScript_10:
	goto MyScript_2

MyScript_13:
	stuff
	before
	goto MyScript_5

