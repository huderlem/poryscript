MyScript::
	goto MyScript_3

MyScript_1:
	blah
	return

MyScript_2:
	goto MyScript_6

MyScript_3:
	message
	goto MyScript_14

MyScript_4:
	goto MyScript_9

MyScript_5:
	goto MyScript_7

MyScript_6:
	goto_if_set FLAG_1, MyScript_4
	goto MyScript_5

MyScript_7:
	goto_if_set FLAG_2, MyScript_4
	goto MyScript_1

MyScript_8:
	goto MyScript_10

MyScript_9:
	compare VAR_1, 2
	goto_if_eq MyScript_3
	goto MyScript_8

MyScript_10:
	compare VAR_2, 3
	goto_if_eq MyScript_3
	goto MyScript_1

MyScript_11:
	goto MyScript_20

MyScript_12:
	hey
	goto MyScript_11

MyScript_13:
	goto MyScript_16

MyScript_14:
	goto_if_unset FLAG_3, MyScript_12
	goto MyScript_13

MyScript_15:
	goto MyScript_17

MyScript_16:
	compare_var_to_value VAR_44, ( 0x4000 + ( 3 ) + 1 )
	goto_if_gt MyScript_15
	goto MyScript_11

MyScript_17:
	compare VAR_55, 5
	goto_if_le MyScript_12
	goto MyScript_11

MyScript_18:
	baz -24, 17
	goto MyScript_2

MyScript_19:
	goto MyScript_22

MyScript_20:
	checktrainerflag TRAINER_BLUE
	goto_if 1, MyScript_18
	goto MyScript_19

MyScript_21:
	goto MyScript_23

MyScript_22:
	checktrainerflag TRAINER_RED
	goto_if 0, MyScript_21
	goto MyScript_2

MyScript_23:
	checktrainerflag TRAINER_FOO
	goto_if 1, MyScript_18
	goto MyScript_2

