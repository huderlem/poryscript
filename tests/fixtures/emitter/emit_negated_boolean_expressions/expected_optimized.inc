MyScript::
	goto_if_set FLAG_1, MyScript_3
MyScript_1:
	release
	return

MyScript_2:
	dostuff
	goto MyScript_1

MyScript_3:
	goto_if_unset FLAG_2, MyScript_2
	compare VAR_1, 0
	goto_if_eq MyScript_2
	goto MyScript_1


MyScript2::
	compare VAR_2, 2
	goto_if_ge MyScript2_2
	goto_if_set FLAG_2, MyScript2_5
MyScript2_1:
	release
	return

MyScript2_2:
	dostuff
	goto MyScript2_1

MyScript2_5:
	compare VAR_1, 3
	goto_if_le MyScript2_2
	goto MyScript2_1


MyScript3::
	compare VAR_1, 2
	goto_if_gt MyScript3_2
	compare VAR_2, 3
	goto_if_lt MyScript3_2
	checktrainerflag TRAINER_1
	goto_if 1, MyScript3_2
MyScript3_1:
	release
	return

MyScript3_2:
	dostuff
	goto MyScript3_1


MyScript4::
	goto_if_set FLAG_1, MyScript4_3
MyScript4_1:
	release
	return

MyScript4_2:
	dostuff
	goto MyScript4_1

MyScript4_3:
	compare VAR_1, 1
	goto_if_ne MyScript4_5
	compare VAR_2, 2
	goto_if_ne MyScript4_5
	goto MyScript4_1

MyScript4_5:
	compare VAR_3, 3
	goto_if_ne MyScript4_2
	goto MyScript4_1


MyScript5::
	goto_if_set FLAG_1, MyScript5_2
	compare VAR_1, 1
	goto_if_ne MyScript5_5
MyScript5_1:
	release
	return

MyScript5_2:
	dostuff
	goto MyScript5_1

MyScript5_5:
	compare VAR_2, 2
	goto_if_ne MyScript5_7
	compare VAR_3, 3
	goto_if_ne MyScript5_7
	goto MyScript5_1

MyScript5_7:
	checktrainerflag TRAINER_1
	goto_if 1, MyScript5_2
	goto MyScript5_1


MyScript6::
	goto_if_set FLAG_1, MyScript6_3
MyScript6_1:
	release
	return

MyScript6_2:
	dostuff
	goto MyScript6_1

MyScript6_3:
	goto_if_unset FLAG_2, MyScript6_2
	compare VAR_1, 0
	goto_if_ne MyScript6_2
	compare VAR_4, 0
	goto_if_ne MyScript6_2
	goto MyScript6_1

