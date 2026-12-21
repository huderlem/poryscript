MyScript::
MyScript_3:
	message
	goto_if_unset FLAG_3, MyScript_12
	compare_var_to_value VAR_44, ( 0x4000 + ( 3 ) + 1 )
	goto_if_gt MyScript_15
MyScript_11:
	checktrainerflag TRAINER_BLUE
	goto_if 1, MyScript_18
	checktrainerflag TRAINER_RED
	goto_if 0, MyScript_21
MyScript_2:
	goto_if_set FLAG_1, MyScript_4
	goto_if_set FLAG_2, MyScript_4
MyScript_1:
	blah
	return

MyScript_4:
	compare VAR_1, 2
	goto_if_eq MyScript_3
	compare VAR_2, 3
	goto_if_eq MyScript_3
	goto MyScript_1

MyScript_12:
	hey
	goto MyScript_11

MyScript_15:
	compare VAR_55, 5
	goto_if_le MyScript_12
	goto MyScript_11

MyScript_18:
	baz -24, 17
	goto MyScript_2

MyScript_21:
	checktrainerflag TRAINER_FOO
	goto_if 1, MyScript_18
	goto MyScript_2

